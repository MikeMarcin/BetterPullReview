#include "bpr/application/clone_link_host.hpp"
#include "bpr/application/operation_diagnostics.hpp"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <filesystem>
#include <thread>
#include <utility>

namespace bpr::application {
	namespace {
		[[nodiscard]] constexpr auto lower(const char aCharacter) noexcept -> char
		{
			return aCharacter >= 'A' && aCharacter <= 'Z' ? static_cast<char>(aCharacter - 'A' + 'a') : aCharacter;
		}

		[[nodiscard]] auto same_text(const std::string_view aLeft, const std::string_view aRight) noexcept -> bool
		{
			return aLeft.size() == aRight.size() && std::ranges::equal(aLeft, aRight, [](const char aA, const char aB) { return lower(aA) == lower(aB); });
		}

		/// The link that belongs to a repository: same host, then the same
		/// identity when both know one, else the same owner and name.
		[[nodiscard]] auto belongs(const repository_link& aLink, const clone_repository& aRepository) noexcept -> bool
		{
			if (!same_text(aLink.Host, aRepository.Host)) {
				return false;
			}
			if (aLink.Repository != 0U && aRepository.Repository != 0U) {
				return aLink.Repository == aRepository.Repository;
			}
			return same_text(aLink.Owner, aRepository.Owner) && same_text(aLink.Name, aRepository.Name);
		}

		[[nodiscard]] auto target_of(const clone_repository& aRepository) -> core::clone_target
		{
			return { .Host = aRepository.Host, .Owner = aRepository.Owner, .Name = aRepository.Name };
		}

		/// [[BPR-1879]]. Whether \p aPath is a folder directly inside the
		/// profile's folder of kept clones.
		[[nodiscard]] auto kept_path(const std::string& aRoot, const std::string& aPath) -> bool
		{
			if (aRoot.empty() || aPath.empty()) {
				return false;
			}
			const auto path = std::filesystem::path{ aPath }.lexically_normal();
			return path.has_filename() && path.parent_path() == std::filesystem::path{ aRoot }.lexically_normal();
		}

		/// [[BPR-1879]]. The kept clone's folder name: the host and the
		/// repository's identity, so a renamed repository keeps its clone, or
		/// its owner and name while the identity is unknown. Only letters,
		/// digits, `.`, `-` and `_`.
		[[nodiscard]] auto kept_name(const clone_repository& aRepository) -> std::string
		{
			auto name = aRepository.Host + "-" + (aRepository.Repository != 0U ? std::to_string(aRepository.Repository) : aRepository.Owner + "-" + aRepository.Name);
			for (auto& character : name) {
				const auto byte = static_cast<unsigned char>(character);
				if (!((byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9') || byte == '.' || byte == '-' || byte == '_')) {
					character = '_';
				}
			}
			while (name.starts_with('.')) {
				name.front() = '_';
			}
			return name;
		}
	} // namespace

	auto link_for_repository(const std::span<const repository_link> aLinks, const clone_repository& aRepository) -> std::optional<repository_link>
	{
		const auto found = std::ranges::find_if(aLinks, [&aRepository](const repository_link& aLink) { return belongs(aLink, aRepository); });
		return found == aLinks.end() ? std::nullopt : std::optional{ *found };
	}

	auto recheck_link(const repository_link& aLink, const std::optional<core::clone_candidate>& aRead, const clone_repository& aRepository, const std::span<const std::string> aFolders)
		-> std::expected<repository_link, clone_link_problem>
	{
		if (!aRead) {
			return std::unexpected{ clone_link_problem::not_a_clone };
		}
		const auto candidates = std::vector{ *aRead };
		auto       matches    = core::match_clones(candidates, target_of(aRepository), aFolders, aLink.Path);
		if (matches.empty()) {
			// A renamed repository: its clone's remote still names the name
			// it was linked under, which GitHub redirects.
			matches = core::match_clones(candidates, core::clone_target{ .Host = aLink.Host, .Owner = aLink.Owner, .Name = aLink.Name }, aFolders, aLink.Path);
		}
		if (matches.empty()) {
			return std::unexpected{ clone_link_problem::no_matching_remote };
		}
		auto link   = aLink;
		link.Remote = matches.front().Remote;
		return link;
	}

	auto locate_repository_clones(const clone_repository& aRepository, const clone_lookup& aLookup, const std::stop_token aStop) -> std::vector<located_clone>
	{
		auto located = std::vector<located_clone>{ };
		auto linked  = std::string{ };
		if (const auto link = link_for_repository(aLookup.Links, aRepository); link && !link->PrivateCopy && aLookup.Reads.Read) {
			auto read = aLookup.Reads.Read(link->Path);
			if (recheck_link(*link, read, aRepository, aLookup.Folders)) {
				linked = read->Path;
				located.push_back({ .Clone = std::move(*read), .Linked = true });
			}
		}
		if (aLookup.Folders.empty() || !aLookup.Reads.Scan || aStop.stop_requested()) {
			return located;
		}
		const auto scanned = aLookup.Reads.Scan(aLookup.Folders, aStop);
		for (const auto& match : core::match_clones(scanned, target_of(aRepository), aLookup.Folders, linked)) {
			if (match.Path == linked) {
				continue;
			}
			const auto candidate = std::ranges::find(scanned, match.Path, &core::clone_candidate::Path);
			if (candidate != scanned.end()) {
				located.push_back({ .Clone = *candidate, .Linked = false });
			}
		}
		return located;
	}

	struct clone_link_host::implementation final : std::enable_shared_from_this<implementation>
	{
		explicit implementation(clone_link_dependencies aDependencies)
			: Dependencies{ std::move(aDependencies) }
		{ }

		template <typename Task, typename Settle>
		void off_lane(Task aTask, Settle aSettle)
		{
			if (Closing || Dependencies.Effects == nullptr || Dependencies.Decision == nullptr) {
				return;
			}
			++Outstanding;
			try {
				Dependencies.Effects->post([self = shared_from_this(), task = std::move(aTask), settle = std::move(aSettle)]() mutable {
					if (self->Closing) {
						--self->Outstanding;
						return;
					}
					auto result = std::optional<decltype(task())>{ };
					try {
						result.emplace(task());
					} catch (...) { }
					try {
						self->Dependencies.Decision->post([owner = self, reply = std::move(settle), answer = std::move(result)]() mutable {
							--owner->Outstanding;
							if (!owner->Closing && answer) {
								reply(std::move(*answer));
							}
						});
					} catch (...) {
						--self->Outstanding;
					}
				});
			} catch (...) {
				--Outstanding;
			}
		}

		void publish()
		{
			auto& view       = Projection;
			view.Suggestions = std::vector<std::string>{ };
			for (const auto& suggestion : Existing) {
				if (!std::ranges::contains(view.Folders, suggestion)) {
					view.Suggestions.push_back(suggestion);
				}
			}
			++view.Generation;
			if (Dependencies.Publish) {
				try {
					Dependencies.Publish(view);
				} catch (...) { }
			}
		}

		void save_folders()
		{
			if (Dependencies.Store == nullptr) {
				return;
			}
			off_lane([store = Dependencies.Store, folders = Projection.Folders] { return store->store_clone_folders(folders); }, [](bool) { });
		}

		[[nodiscard]] auto link_for(const clone_repository& aRepository) const -> std::optional<repository_link> { return link_for_repository(Projection.Links, aRepository); }

		/// Checks the observed repository's link again, by the same metadata
		/// read as discovery.
		void verify()
		{
			const auto generation = ++VerifyGeneration;
			Projection.Linked.reset();
			Projection.Problem   = clone_link_problem::none;
			Projection.Verifying = false;
			if (!Projection.Repository) {
				publish();
				return;
			}
			auto remembered = link_for(*Projection.Repository);
			if (!remembered || remembered->PrivateCopy) {
				Projection.Linked = std::move(remembered);
				publish();
				return;
			}
			Projection.Verifying = true;
			publish();
			auto clonePath = remembered->Path;
			off_lane(
				[read = Dependencies.Reads.Read, path = std::move(clonePath)] { return read ? read(path) : std::optional<core::clone_candidate>{ }; },
				[self = shared_from_this(), generation, link = std::move(*remembered), watch = operation_stopwatch{ }](std::optional<core::clone_candidate> aRead) mutable {
					if (generation != self->VerifyGeneration || !self->Projection.Repository) {
						return;
					}
					// [[BPR-1831]]. The check's end, as the problem it found.
					const auto recordCheck = [&self, &watch] {
						const auto problem = self->Projection.Problem;
						record_operation(self->Dependencies.Log.get(), { .Action = core::operation_action::clone_verify, .Failure = problem == clone_link_problem::not_a_clone ? core::operation_failure::not_a_clone : problem == clone_link_problem::no_matching_remote ? core::operation_failure::no_matching_remote
																																																																		  : core::operation_failure::none,
																		 .DurationMilliseconds = watch.milliseconds() });
					};
					self->Projection.Verifying = false;
					// [[BPR-2510]]. The same check Author's worktree lookup makes.
					if (auto checked = recheck_link(link, aRead, *self->Projection.Repository, self->Projection.Folders)) {
						self->Projection.Linked = std::move(*checked);
					} else {
						self->Projection.Problem = checked.error();
					}
					recordCheck();
					self->publish();
				});
		}

		void store_link(repository_link aLink)
		{
			auto& links = Projection.Links;
			std::erase_if(links, [&aLink](const repository_link& aOther) {
				return same_text(aOther.Host, aLink.Host) && aOther.Repository == aLink.Repository && same_text(aOther.Owner, aLink.Owner) && same_text(aOther.Name, aLink.Name);
			});
			if (Projection.Repository) {
				std::erase_if(links, [this](const repository_link& aOther) { return belongs(aOther, *Projection.Repository); });
			}
			links.push_back(aLink);
			Projection.Linked  = aLink;
			Projection.Problem = clone_link_problem::none;
			if (Dependencies.Store != nullptr) {
				off_lane([store = Dependencies.Store, link = std::move(aLink)] { return store->store_link(link); }, [](bool) { });
			}
		}

		void discover()
		{
			const auto generation = ++DiscoverGeneration;
			if (!Projection.Repository || Projection.Folders.empty()) {
				Projection.Matches.clear();
				Projection.Discovering = false;
				Projection.Discovered  = true;
				publish();
				return;
			}
			Projection.Discovering = true;
			publish();
			// [[BPR-1831]]. A scan records its start and its end, counting the
			// clones it found; a scan that threw is a failure.
			record_operation(Dependencies.Log.get(), { .Action = core::operation_action::clone_scan }, true);
			off_lane(
				[scan = Dependencies.Reads.Scan, folders = Projection.Folders, log = Dependencies.Log] {
					const auto watch = operation_stopwatch{ };
					try {
						auto found = scan ? scan(folders, { }) : std::vector<core::clone_candidate>{ };
						record_operation(log.get(), { .Action = core::operation_action::clone_scan, .DurationMilliseconds = watch.milliseconds(), .Count = static_cast<std::uint32_t>(std::min<std::size_t>(found.size(), 0xFFFFFFFFU)) });
						return found;
					} catch (...) {
						record_operation(log.get(), { .Action = core::operation_action::clone_scan, .Failure = core::operation_failure::scan_failed, .DurationMilliseconds = watch.milliseconds() });
						throw;
					}
				},
				[self = shared_from_this(), generation](std::vector<core::clone_candidate> aFound) {
					if (generation != self->DiscoverGeneration || !self->Projection.Repository) {
						return;
					}
					const auto linked            = self->Projection.Linked ? self->Projection.Linked->Path : std::string{ };
					self->Projection.Matches     = core::match_clones(aFound, target_of(*self->Projection.Repository), self->Projection.Folders, linked);
					self->Projection.Discovering = false;
					self->Projection.Discovered  = true;
					self->publish();
				});
		}

		/// [[BPR-1879]]. The kept clone's folder for the observed repository.
		[[nodiscard]] auto kept_location() const -> std::string
		{
			if (!Projection.Repository || Dependencies.ManagedRoot.empty()) {
				return { };
			}
			return (std::filesystem::path{ Dependencies.ManagedRoot }.lexically_normal() / kept_name(*Projection.Repository)).string();
		}

		/// [[BPR-1879]]. A link is the kept clone when its folder is in the
		/// profile's folder of kept clones.
		void mark_kept(repository_link& aLink) const { aLink.Managed = !aLink.PrivateCopy && kept_path(Dependencies.ManagedRoot, aLink.Path); }

		/// [[BPR-1879]]. Links the kept clone at \p aPath, as Choose does a
		/// folder: it must be a clone whose remote names the repository.
		[[nodiscard]] auto link_kept(const clone_repository& aRepository, const core::clone_candidate& aRead) -> bool
		{
			const auto candidates = std::vector{ aRead };
			const auto matches    = core::match_clones(candidates, target_of(aRepository), Projection.Folders, aRead.Path);
			if (matches.empty()) {
				return false;
			}
			auto link       = repository_link{ };
			link.Host       = aRepository.Host;
			link.Repository = aRepository.Repository;
			link.Owner      = aRepository.Owner;
			link.Name       = aRepository.Name;
			link.Path       = matches.front().Path;
			link.Remote     = matches.front().Remote;
			mark_kept(link);
			if (!valid(link) || !link.Managed) {
				return false;
			}
			store_link(std::move(link));
			return true;
		}

		clone_link_dependencies Dependencies;
		clone_link_projection   Projection;
		std::stop_source        Keeping;
		std::uint64_t           KeepGeneration = 0U;
		std::atomic_bool        ProgressPending{ false };
		std::atomic_uint64_t    ProgressBytes{ 0U };
		// [[BPR-2498]]. Fetch the full head: its stop and generation.
		std::stop_source         FullHeadStop;
		std::uint64_t            FullHeadGeneration = 0U;
		std::vector<std::string> Existing;
		std::uint64_t            FolderRevision     = 0U;
		std::uint64_t            VerifyGeneration   = 0U;
		std::uint64_t            DiscoverGeneration = 0U;
		std::uint64_t            ChoiceGeneration   = 0U;
		std::atomic_bool         Closing{ false };
		std::atomic_size_t       Outstanding{ 0U };
	};

	clone_link_host::clone_link_host(clone_link_dependencies aDependencies)
		: Implementation{ std::make_shared<implementation>(std::move(aDependencies)) }
	{ }

	clone_link_host::~clone_link_host() { shutdown(); }

	void clone_link_host::load()
	{
		auto& host = *Implementation;
		struct loaded
		{
			std::optional<std::vector<std::string>>     Folders;
			std::optional<std::vector<repository_link>> Links;
			std::vector<std::string>                    Existing;
		};
		host.off_lane(
			[store = host.Dependencies.Store, existing = host.Dependencies.Reads.Existing, home = host.Dependencies.Home, windows = host.Dependencies.Windows, log = host.Dependencies.Log] {
				auto answer = loaded{ };
				if (store != nullptr) {
					const auto watch = operation_stopwatch{ };
					answer.Folders   = store->load_clone_folders();
					answer.Links     = store->load_links();
					// [[BPR-1831]]. The store read's end, counting the links.
					record_operation(log.get(), { .Action = core::operation_action::clone_load, .Failure = answer.Folders && answer.Links ? core::operation_failure::none : core::operation_failure::store_unreadable, .DurationMilliseconds = watch.milliseconds(), .Count = answer.Links ? static_cast<std::uint32_t>(std::min<std::size_t>(answer.Links->size(), 0xFFFFFFFFU)) : 0U });
				}
				if (existing) {
					const auto usual = core::usual_clone_folders(home, windows);
					answer.Existing  = existing(usual);
				}
				return answer;
			},
			[self = Implementation, revision = host.FolderRevision](loaded aLoaded) {
				// [[BPR-2603]]. Settings can accept a new list before the
				// initial read returns. Keep that edit, even if the reviewer
				// removed the last folder. Links and suggestions still load.
				if (aLoaded.Folders && revision == self->FolderRevision) {
					self->Projection.Folders = std::move(*aLoaded.Folders);
				}
				if (aLoaded.Links) {
					self->Projection.Links = std::move(*aLoaded.Links);
					for (auto& link : self->Projection.Links) {
						self->mark_kept(link);
					}
				}
				self->Existing          = std::move(aLoaded.Existing);
				self->Projection.Loaded = true;
				self->verify();
			});
	}

	void clone_link_host::observe_repository(std::optional<clone_repository> aRepository)
	{
		auto& host = *Implementation;
		if (host.Projection.Repository == aRepository) {
			return;
		}
		// [[BPR-1879]]. A kept clone is downloaded for the repository on
		// screen; another repository stops it.
		const auto sameRepository = host.Projection.Repository && aRepository && host.Projection.Repository->Host == aRepository->Host
			&& host.Projection.Repository->Repository == aRepository->Repository && host.Projection.Repository->Owner == aRepository->Owner
			&& host.Projection.Repository->Name == aRepository->Name;
		if (!sameRepository) {
			host.Keeping.request_stop();
			++host.KeepGeneration;
			host.Projection.Keeping = { };
			// [[BPR-2498]]. And a fetch of another repository's head.
			host.FullHeadStop.request_stop();
			++host.FullHeadGeneration;
			host.Projection.FullHead   = core::full_head_fetch_state::none;
			host.Projection.FullHeadOf = std::nullopt;
		}
		host.Projection.Repository      = std::move(aRepository);
		host.Projection.ManagedLocation = host.Projection.Repository && host.Projection.Repository->CanKeep ? host.kept_location() : std::string{ };
		host.Projection.Matches.clear();
		host.Projection.Discovered = false;
		host.verify();
	}

	void clone_link_host::keep_clone()
	{
		auto& host = *Implementation;
		if (host.Closing || !host.Projection.Repository || !host.Projection.Repository->CanKeep || host.Projection.ManagedLocation.empty() || !host.Dependencies.Keep
			|| host.Dependencies.Decision == nullptr || host.Projection.Keeping.State == managed_clone_state::downloading) {
			return;
		}
		auto prepared = host.Dependencies.Keep(*host.Projection.Repository, host.Projection.ManagedLocation);
		if (!prepared) {
			host.Projection.Keeping = { .State = managed_clone_state::failed, .Received = 0U, .Failure = managed_clone_failure::unavailable };
			host.publish();
			return;
		}
		host.Keeping            = std::stop_source{ };
		const auto generation   = ++host.KeepGeneration;
		host.Projection.Keeping = { .State = managed_clone_state::downloading, .Received = 0U, .Failure = std::nullopt };
		host.ProgressPending    = false;
		host.ProgressBytes      = 0U;
		auto       kept         = *host.Projection.Repository;
		auto       location     = host.Projection.ManagedLocation;
		const auto stop         = host.Keeping.get_token();
		const auto watch        = operation_stopwatch{ };
		record_operation(host.Dependencies.Log.get(), { .Action = core::operation_action::clone_keep }, true);
		host.publish();
		++host.Outstanding;
		struct finished
		{
			std::optional<core::clone_candidate> Read;
			std::optional<managed_clone_error>   Error;
		};
		try {
			// Its own worker: a large repository's download takes minutes, and
			// neither the decision lane nor the shared effect lane may wait on it.
			std::thread{ [self = Implementation, generation, repository = std::move(kept), destination = std::move(location), stop, watch, job = std::move(prepared)]() mutable {
				auto outcome = finished{ };
				try {
					// A kept clone already in place is linked as it is.
					auto read = self->Dependencies.Reads.Read ? self->Dependencies.Reads.Read(destination) : std::optional<core::clone_candidate>{ };
					if (!read) {
						const auto progress = [weak = std::weak_ptr{ self }, generation](const std::uint64_t aBytes) {
							const auto owner = weak.lock();
							if (!owner || owner->Closing) {
								return;
							}
							owner->ProgressBytes = aBytes;
							if (owner->ProgressPending.exchange(true)) {
								return;
							}
							++owner->Outstanding;
							try {
								owner->Dependencies.Decision->post([owner, generation] {
									--owner->Outstanding;
									owner->ProgressPending = false;
									if (owner->Closing || generation != owner->KeepGeneration || owner->Projection.Keeping.State != managed_clone_state::downloading) {
										return;
									}
									owner->Projection.Keeping.Received = owner->ProgressBytes;
									owner->publish();
								});
							} catch (...) {
								--owner->Outstanding;
								owner->ProgressPending = false;
							}
						};
						auto made = job(progress, stop);
						if (!made) {
							outcome.Error = std::move(made.error());
						} else {
							read = self->Dependencies.Reads.Read ? self->Dependencies.Reads.Read(destination) : std::optional<core::clone_candidate>{ };
						}
					}
					outcome.Read = std::move(read);
				} catch (...) {
					outcome.Error = managed_clone_error{ managed_clone_failure::failed, { } };
				}
				const auto failure = outcome.Error ? outcome.Error->Failure : (outcome.Read ? std::optional<managed_clone_failure>{ } : std::optional{ managed_clone_failure::failed });
				record_operation(self->Dependencies.Log.get(), { .Action = core::operation_action::clone_keep, .Failure = !failure ? core::operation_failure::none : *failure == managed_clone_failure::cancelled ? core::operation_failure::cancelled
																																																				  : core::operation_failure::keep_failed,
																 .DurationMilliseconds = watch.milliseconds() });
				try {
					self->Dependencies.Decision->post([self, generation, linked = std::move(repository), ended = std::move(outcome), failure]() mutable {
						--self->Outstanding;
						if (self->Closing || generation != self->KeepGeneration) {
							return;
						}
						if (!failure && ended.Read && self->link_kept(linked, *ended.Read)) {
							self->Projection.Keeping = { };
							self->publish();
							return;
						}
						const auto why           = failure.value_or(managed_clone_failure::failed);
						self->Projection.Keeping = why == managed_clone_failure::cancelled ? managed_clone_projection{ } : managed_clone_projection{ .State = managed_clone_state::failed, .Received = 0U, .Failure = why };
						self->publish();
					});
				} catch (...) {
					--self->Outstanding;
				}
			} }.detach();
		} catch (...) {
			--host.Outstanding;
			host.Projection.Keeping = { .State = managed_clone_state::failed, .Received = 0U, .Failure = managed_clone_failure::failed };
			host.publish();
		}
	}

	void clone_link_host::cancel_keeping()
	{
		auto& host = *Implementation;
		if (host.Projection.Keeping.State == managed_clone_state::downloading) {
			host.Keeping.request_stop();
		}
	}

	/// [[BPR-2498]]. Like the kept clone's download: on its own worker, its
	/// end posted to the decision lane, quiescence waiting for it, and a
	/// later generation, another repository or shutdown making it moot.
	void clone_link_host::fetch_full_head()
	{
		auto& host = *Implementation;
		if (host.Closing || !host.Dependencies.FetchFullHead || host.Dependencies.Decision == nullptr || host.Projection.FullHead == core::full_head_fetch_state::fetching) {
			return;
		}
		auto prepared = host.Dependencies.FetchFullHead();
		if (!prepared || !prepared->Job) {
			host.Projection.FullHead   = core::full_head_fetch_state::failed;
			host.Projection.FullHeadOf = prepared ? std::optional{ prepared->Head } : std::nullopt;
			host.publish();
			return;
		}
		host.FullHeadStop          = std::stop_source{ };
		const auto generation      = ++host.FullHeadGeneration;
		const auto stop            = host.FullHeadStop.get_token();
		host.Projection.FullHead   = core::full_head_fetch_state::fetching;
		host.Projection.FullHeadOf = prepared->Head;
		host.publish();
		++host.Outstanding;
		try {
			std::thread{ [self = Implementation, generation, stop, job = std::move(prepared->Job)]() mutable {
				auto ended = std::optional<managed_clone_failure>{ };
				try {
					if (auto fetched = job(stop); !fetched) {
						ended = fetched.error().Failure;
					}
				} catch (...) {
					ended = managed_clone_failure::failed;
				}
				try {
					self->Dependencies.Decision->post([self, generation, ended] {
						--self->Outstanding;
						if (self->Closing || generation != self->FullHeadGeneration) {
							return;
						}
						// A stop offers the fetch again. [[BPR-2499]]. A busy
						// clone and one that cannot take the head say so.
						self->Projection.FullHead = !ended                      ? core::full_head_fetch_state::fetched
							: *ended == managed_clone_failure::cancelled        ? core::full_head_fetch_state::none
							: *ended == managed_clone_failure::clone_busy       ? core::full_head_fetch_state::busy
							: *ended == managed_clone_failure::clone_unsuitable ? core::full_head_fetch_state::unsuitable
																				: core::full_head_fetch_state::failed;
						self->publish();
					});
				} catch (...) {
					--self->Outstanding;
				}
			} }.detach();
		} catch (...) {
			--host.Outstanding;
			host.Projection.FullHead = core::full_head_fetch_state::failed;
			host.publish();
		}
	}

	void clone_link_host::stop_full_head_fetch()
	{
		auto& host = *Implementation;
		if (host.Projection.FullHead == core::full_head_fetch_state::fetching) {
			host.FullHeadStop.request_stop();
		}
	}

	void clone_link_host::look_again() { Implementation->discover(); }

	void clone_link_host::set_clone_folders(std::vector<std::string> aFolders)
	{
		auto& host = *Implementation;
		auto  kept = std::vector<std::string>{ };
		for (auto& folder : aFolders) {
			if (kept.size() < core::maximum_clone_folders && core::valid_clone_folder(folder, host.Dependencies.Windows) && !std::ranges::contains(kept, folder)) {
				kept.push_back(std::move(folder));
			}
		}
		if (kept == host.Projection.Folders) {
			return;
		}
		++host.FolderRevision;
		host.Projection.Folders = std::move(kept);
		host.save_folders();
		host.discover();
	}

	void clone_link_host::add_clone_folder(std::string aFolder)
	{
		auto folders = Implementation->Projection.Folders;
		folders.push_back(std::move(aFolder));
		set_clone_folders(std::move(folders));
	}

	void clone_link_host::remove_clone_folder(const std::string& aFolder)
	{
		auto folders = Implementation->Projection.Folders;
		std::erase(folders, aFolder);
		set_clone_folders(std::move(folders));
	}

	void clone_link_host::choose_clone(std::string aPath, std::function<void(clone_choice_answer)> aAnswered)
	{
		auto& host = *Implementation;
		if (!host.Projection.Repository) {
			if (aAnswered) {
				aAnswered(clone_choice_answer::not_saved);
			}
			return;
		}
		const auto generation = ++host.ChoiceGeneration;
		auto       inspected  = aPath;
		host.off_lane(
			[read = host.Dependencies.Reads.Read, path = std::move(inspected)] { return read ? read(path) : std::optional<core::clone_candidate>{ }; },
			[self = Implementation, generation, answered = std::move(aAnswered)](std::optional<core::clone_candidate> aRead) {
				if (generation != self->ChoiceGeneration || !self->Projection.Repository) {
					return;
				}
				const auto reply = [&answered](const clone_choice_answer aAnswer) {
					if (answered) {
						answered(aAnswer);
					}
				};
				if (!aRead) {
					reply(clone_choice_answer::not_a_clone);
					return;
				}
				const auto& repository = *self->Projection.Repository;
				const auto  candidates = std::vector{ *aRead };
				const auto  matches    = core::match_clones(candidates, target_of(repository), self->Projection.Folders, aRead->Path);
				if (matches.empty()) {
					reply(clone_choice_answer::no_matching_remote);
					return;
				}
				auto link       = repository_link{ };
				link.Host       = repository.Host;
				link.Repository = repository.Repository;
				link.Owner      = repository.Owner;
				link.Name       = repository.Name;
				link.Path       = matches.front().Path;
				link.Remote     = matches.front().Remote;
				if (!valid(link)) {
					reply(clone_choice_answer::not_saved);
					return;
				}
				self->store_link(std::move(link));
				self->publish();
				reply(clone_choice_answer::linked);
			});
	}

	void clone_link_host::use_private_copy()
	{
		auto& host = *Implementation;
		if (!host.Projection.Repository) {
			return;
		}
		const auto& repository = *host.Projection.Repository;
		auto        link       = repository_link{ };
		link.Host              = repository.Host;
		link.Repository        = repository.Repository;
		link.Owner             = repository.Owner;
		link.Name              = repository.Name;
		link.PrivateCopy       = true;
		if (!valid(link)) {
			return;
		}
		host.store_link(std::move(link));
		host.publish();
	}

	void clone_link_host::forget(const repository_link& aLink)
	{
		auto& host = *Implementation;
		std::erase(host.Projection.Links, aLink);
		if (host.Projection.Linked == aLink) {
			host.Projection.Linked.reset();
		}
		if (host.Dependencies.Store != nullptr) {
			host.off_lane([store = host.Dependencies.Store, link = aLink] { return store->forget_link(link.Host, link.Repository, link.Owner, link.Name); }, [](bool) { });
		}
		host.publish();
	}

	auto clone_link_host::repository_chosen() const noexcept -> bool
	{
		const auto& view = Implementation->Projection;
		return view.Repository && view.Linked && view.Problem == clone_link_problem::none;
	}

	auto clone_link_host::projection() const -> clone_link_projection { return Implementation->Projection; }

	void clone_link_host::shutdown() noexcept
	{
		Implementation->Closing = true;
		// [[BPR-1879]]. A download stops; quiescence waits for its worker.
		Implementation->Keeping.request_stop();
		// [[BPR-2498]]. So does a fetch of the full head.
		Implementation->FullHeadStop.request_stop();
	}

	auto clone_link_host::is_quiescent() const noexcept -> bool { return Implementation->Outstanding == 0U; }
} // namespace bpr::application
