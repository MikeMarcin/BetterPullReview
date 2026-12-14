#include "bpr/core/feedback_response.hpp"

#include "bpr/core/sha256.hpp"
#include "bpr/core/utf8.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <array>
#include <utility>

namespace bpr::core::detail {
	struct wire_feedback_response_commit
	{
		std::string              Subject;
		std::string              Description;
		std::vector<std::string> Files;
		std::vector<std::string> LeftOut;
	};
	struct wire_feedback_response_step
	{
		std::string   Kind;
		std::string   State;
		std::string   Subject;
		std::string   Thread;
		std::uint64_t Draft    = 0U;
		std::uint64_t Revision = 0U;
		std::string   Text;
		bool          Fixed = false;
		std::string   Seen;
		std::string   Why;
		bool          Unknown = false;
	};
	struct wire_feedback_response
	{
		std::string                                  Plan;
		std::string                                  Branch;
		std::optional<wire_feedback_response_commit> Commit;
		std::vector<wire_feedback_response_step>     Steps;
		std::string                                  Made;
		std::int64_t                                 At = 0;
		std::string                                  Head;
	};
	/// The plan as its identity hashes it.
	struct wire_feedback_plan_reply
	{
		std::string   Item;
		std::string   Thread;
		std::uint64_t Draft    = 0U;
		std::uint64_t Revision = 0U;
		std::string   Body;
		bool          Fixed    = false;
		bool          HeldBack = false;
		std::string   Seen;
	};
	struct wire_feedback_plan_choice
	{
		std::string Name;
		bool        Ticked = false;
	};
	struct wire_feedback_plan
	{
		std::optional<wire_feedback_response_commit> Commit;
		std::string                                  Branch;
		std::uint32_t                                Unpushed = 0U;
		std::string                                  Head;
		std::vector<wire_feedback_plan_reply>        Replies;
		std::vector<wire_feedback_plan_choice>       Resolve;
		std::vector<wire_feedback_plan_choice>       Rerequest;
	};
} // namespace bpr::core::detail

template <>
struct glz::meta<bpr::core::detail::wire_feedback_response_commit>
{
	using value_type            = bpr::core::detail::wire_feedback_response_commit;
	static constexpr auto value = object("subject", &value_type::Subject, "description", &value_type::Description, "files", &value_type::Files, "left_out", &value_type::LeftOut);
};
template <>
struct glz::meta<bpr::core::detail::wire_feedback_response_step>
{
	using value_type            = bpr::core::detail::wire_feedback_response_step;
	static constexpr auto value = object("kind", &value_type::Kind, "state", &value_type::State, "subject", &value_type::Subject, "thread", &value_type::Thread, "draft", &value_type::Draft,
										 "revision", &value_type::Revision, "text", &value_type::Text, "fixed", &value_type::Fixed, "seen", &value_type::Seen, "why", &value_type::Why, "unknown",
										 &value_type::Unknown);
};
template <>
struct glz::meta<bpr::core::detail::wire_feedback_response>
{
	using value_type            = bpr::core::detail::wire_feedback_response;
	static constexpr auto value = object("plan", &value_type::Plan, "branch", &value_type::Branch, "commit", &value_type::Commit, "steps", &value_type::Steps, "made", &value_type::Made, "at",
										 &value_type::At, "head", &value_type::Head);
};
template <>
struct glz::meta<bpr::core::detail::wire_feedback_plan_reply>
{
	using value_type            = bpr::core::detail::wire_feedback_plan_reply;
	static constexpr auto value = object("item", &value_type::Item, "thread", &value_type::Thread, "draft", &value_type::Draft, "revision", &value_type::Revision, "body", &value_type::Body,
										 "fixed", &value_type::Fixed, "held_back", &value_type::HeldBack, "seen", &value_type::Seen);
};
template <>
struct glz::meta<bpr::core::detail::wire_feedback_plan_choice>
{
	using value_type            = bpr::core::detail::wire_feedback_plan_choice;
	static constexpr auto value = object("name", &value_type::Name, "ticked", &value_type::Ticked);
};
template <>
struct glz::meta<bpr::core::detail::wire_feedback_plan>
{
	using value_type            = bpr::core::detail::wire_feedback_plan;
	static constexpr auto value = object("commit", &value_type::Commit, "branch", &value_type::Branch, "unpushed", &value_type::Unpushed, "head", &value_type::Head, "replies", &value_type::Replies, "resolve",
										 &value_type::Resolve, "rerequest", &value_type::Rerequest);
};

namespace bpr::core {
	namespace {
		constexpr auto record_options = glz::opts{ .error_on_unknown_keys = true };

		constexpr auto step_kinds = std::array{
			std::pair{ response_step_kind::commit, std::string_view{ "commit" } },
			std::pair{ response_step_kind::push, std::string_view{ "push" } },
			std::pair{ response_step_kind::observe, std::string_view{ "observe" } },
			std::pair{ response_step_kind::reply, std::string_view{ "reply" } },
			std::pair{ response_step_kind::resolve, std::string_view{ "resolve" } },
			std::pair{ response_step_kind::request_review, std::string_view{ "request_review" } },
		};
		constexpr auto step_states = std::array{
			std::pair{ response_step_state::waiting, std::string_view{ "waiting" } },
			std::pair{ response_step_state::running, std::string_view{ "running" } },
			std::pair{ response_step_state::done, std::string_view{ "done" } },
			std::pair{ response_step_state::failed, std::string_view{ "failed" } },
			std::pair{ response_step_state::not_run, std::string_view{ "not_run" } },
		};

		template <typename Enum, std::size_t Count>
		[[nodiscard]] auto parse(const std::array<std::pair<Enum, std::string_view>, Count>& aNames, const std::string_view aText) -> std::optional<Enum>
		{
			for (const auto& [value, name] : aNames) {
				if (name == aText) {
					return value;
				}
			}
			return std::nullopt;
		}

		[[nodiscard]] auto text_ok(const std::string_view aText, const std::size_t aBound) -> bool { return aText.size() <= aBound && utf8::valid(aText); }

		[[nodiscard]] auto contains(const std::span<const std::string> aItems, const std::string_view aItem) -> bool { return std::ranges::find(aItems, aItem) != aItems.end(); }

		[[nodiscard]] auto sorted_unique(std::vector<std::string> aPaths) -> std::vector<std::string>
		{
			std::ranges::sort(aPaths);
			const auto [first, last] = std::ranges::unique(aPaths);
			aPaths.erase(first, last);
			return aPaths;
		}

		[[nodiscard]] auto lower_hex(const std::array<std::uint8_t, 32>& aBytes) -> std::string
		{
			constexpr auto digits = std::string_view{ "0123456789abcdef" };
			auto           out    = std::string{ };
			out.reserve(aBytes.size() * 2U);
			for (const auto byte : aBytes) {
				out.push_back(digits[byte >> 4U]);
				out.push_back(digits[byte & 0x0FU]);
			}
			return out;
		}

		[[nodiscard]] auto wire_commit(const response_commit& aCommit) -> detail::wire_feedback_response_commit
		{
			return { .Subject = aCommit.Subject, .Description = aCommit.Description, .Files = aCommit.Files, .LeftOut = aCommit.LeftOut };
		}

		/// The thread a `thread:` item names.
		[[nodiscard]] auto thread_of(const std::string_view aItem) -> std::string_view
		{
			constexpr auto prefix = std::string_view{ "thread:" };
			return aItem.starts_with(prefix) ? aItem.substr(prefix.size()) : std::string_view{ };
		}

		[[nodiscard]] auto fixed_by_run(const local_draft* aDraft, const std::string_view aItem) -> bool
		{
			if (aDraft == nullptr || !aDraft->FeedbackFix) {
				return false;
			}
			const auto& items = aDraft->FeedbackFix->Items;
			const auto  found = std::ranges::find(items, aItem, &feedback_fix_item::Item);
			return found != items.end() && found->Outcome == feedback_fix_outcome::changed;
		}

		[[nodiscard]] auto stops(const response_step_state aState) noexcept -> bool { return aState == response_step_state::failed || aState == response_step_state::running; }
	} // namespace

	auto stable_name(const response_step_kind aKind) noexcept -> std::string_view
	{
		for (const auto& [value, name] : step_kinds) {
			if (value == aKind) {
				return name;
			}
		}
		return "commit";
	}

	auto stable_name(const response_step_state aState) noexcept -> std::string_view
	{
		for (const auto& [value, name] : step_states) {
			if (value == aState) {
				return name;
			}
		}
		return "waiting";
	}

	auto stable_name(const response_outcome aOutcome) noexcept -> std::string_view
	{
		switch (aOutcome) {
		case response_outcome::done:    return "done";
		case response_outcome::failed:  return "failed";
		case response_outcome::unknown: return "unknown";
		}
		return "failed";
	}

	auto stable_name(const response_standing aStanding) noexcept -> std::string_view
	{
		switch (aStanding) {
		case response_standing::none:      return "none";
		case response_standing::running:   return "running";
		case response_standing::published: return "published";
		case response_standing::stopped:   return "stopped";
		}
		return "none";
	}

	auto stable_name(const response_resume_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case response_resume_refusal::nothing:    return "nothing";
		case response_resume_refusal::read_first: return "read_first";
		case response_resume_refusal::changed:    return "changed";
		}
		return "nothing";
	}

	// --- The plan ---------------------------------------------------------------------------

	auto default_rerequest(const feedback_source& aSource) -> std::vector<std::string>
	{
		// Each reviewer's latest review decides: one who approved since asking
		// for changes is not asked again.
		auto latest = std::vector<std::pair<std::string, feedback_review_kind>>{ };
		for (const auto& review : aSource.Reviews) {
			if (review.Author.empty() || review.Author == aSource.Viewer) {
				continue;
			}
			if (const auto found = std::ranges::find(latest, review.Author, &std::pair<std::string, feedback_review_kind>::first); found != latest.end()) {
				// A comment-only review does not withdraw a request for changes.
				if (review.Kind != feedback_review_kind::commented) {
					found->second = review.Kind;
				}
			} else {
				latest.emplace_back(review.Author, review.Kind);
			}
		}
		auto out = std::vector<std::string>{ };
		for (const auto& [author, kind] : latest) {
			if (kind == feedback_review_kind::changes_requested) {
				out.push_back(author);
			}
		}
		return out;
	}

	auto plan_feedback_response(const response_facts& aFacts) -> response_plan
	{
		auto plan    = response_plan{ .Branch = std::string{ aFacts.Branch }, .Unpushed = aFacts.Unpushed, .Head = std::string{ aFacts.Head } };
		auto run     = sorted_unique({ aFacts.RunFiles.begin(), aFacts.RunFiles.end() });
		auto all     = sorted_unique({ aFacts.Uncommitted.begin(), aFacts.Uncommitted.end() });
		auto files   = std::vector<std::string>{ };
		auto leftOut = std::vector<std::string>{ };
		for (auto& path : all) {
			(std::ranges::binary_search(run, path) ? files : leftOut).push_back(std::move(path));
		}
		if (!files.empty()) {
			plan.Commit = response_commit{ .Subject = std::string{ aFacts.Subject }, .Description = std::string{ aFacts.Description }, .Files = std::move(files), .LeftOut = std::move(leftOut) };
		}
		// Every unsent reply, in the order the replies view lists them.
		for (const auto& input : aFacts.Replies) {
			auto reply = response_reply{ .Item = "thread:" + input.Thread, .Thread = input.Thread, .Draft = input.Draft, .Revision = input.Revision, .Body = input.Body, .HeldBack = input.HeldBack };
			if (aFacts.List != nullptr) {
				const auto listed = [&reply](const std::vector<feedback_item>& aItems) { return std::ranges::find(aItems, reply.Item, &feedback_item::Id); };
				if (const auto found = listed(aFacts.List->Items); found != aFacts.List->Items.end()) {
					reply.Seen  = found->Latest;
					reply.Fixed = found->Disposition == std::optional{ feedback_disposition::fix } && (aFacts.Manual ? plan.Commit.has_value() : fixed_by_run(aFacts.Draft, reply.Item));
				} else if (const auto waiting = listed(aFacts.List->Awaiting); waiting != aFacts.List->Awaiting.end()) {
					reply.Seen = waiting->Latest;
				}
			}
			plan.Replies.push_back(std::move(reply));
		}
		// A box per listed conversation, ticked only by the author.
		if (aFacts.List != nullptr) {
			for (const auto& item : aFacts.List->Items) {
				if (item.Kind == feedback_item_kind::conversation) {
					const auto thread = std::string{ thread_of(item.Id) };
					plan.Resolve.push_back({ .Name = thread, .Ticked = contains(aFacts.Resolve, thread) });
				}
			}
		}
		// A box per reviewer, ticked by default for those who requested changes.
		if (aFacts.Source != nullptr) {
			const auto defaults = default_rerequest(*aFacts.Source);
			for (const auto& review : aFacts.Source->Reviews) {
				if (review.Author.empty() || review.Author == aFacts.Source->Viewer || std::ranges::find(plan.Rerequest, review.Author, &response_choice::Name) != plan.Rerequest.end()) {
					continue;
				}
				const auto ticked = aFacts.Rerequest != nullptr ? contains(*aFacts.Rerequest, review.Author) : contains(defaults, review.Author);
				plan.Rerequest.push_back({ .Name = review.Author, .Ticked = ticked });
			}
		}
		return plan;
	}

	auto response_pushes(const response_plan& aPlan) noexcept -> bool { return aPlan.Commit.has_value() || aPlan.Unpushed != 0U; }

	auto response_sends(const response_plan& aPlan) noexcept -> bool
	{
		return response_pushes(aPlan) || std::ranges::any_of(aPlan.Replies, [](const response_reply& aReply) { return !aReply.HeldBack; })
			|| std::ranges::any_of(aPlan.Resolve, &response_choice::Ticked) || std::ranges::any_of(aPlan.Rerequest, &response_choice::Ticked);
	}

	auto feedback_response_identity(const response_plan& aPlan) -> std::string
	{
		auto wire = detail::wire_feedback_plan{ .Branch = aPlan.Branch, .Unpushed = aPlan.Unpushed, .Head = aPlan.Head };
		if (aPlan.Commit) {
			wire.Commit = wire_commit(*aPlan.Commit);
		}
		for (const auto& reply : aPlan.Replies) {
			wire.Replies.push_back(
				{ .Item = reply.Item, .Thread = reply.Thread, .Draft = reply.Draft, .Revision = reply.Revision, .Body = reply.Body, .Fixed = reply.Fixed, .HeldBack = reply.HeldBack, .Seen = reply.Seen });
		}
		for (const auto& choice : aPlan.Resolve) {
			wire.Resolve.push_back({ .Name = choice.Name, .Ticked = choice.Ticked });
		}
		for (const auto& choice : aPlan.Rerequest) {
			wire.Rerequest.push_back({ .Name = choice.Name, .Ticked = choice.Ticked });
		}
		auto text = std::string{ };
		if (glz::write_json(wire, text)) {
			return { };
		}
		return lower_hex(sha256(std::span{ reinterpret_cast<const std::uint8_t*>(text.data()), text.size() }));
	}

	auto response_reply_text(const std::string_view aBody, const bool aFixed, const std::string_view aCommit) -> std::string
	{
		auto text = std::string{ aBody };
		if (!aFixed || aCommit.empty()) {
			return text;
		}
		while (!text.empty() && (text.back() == '\n' || text.back() == ' ' || text.back() == '\r' || text.back() == '\t')) {
			text.pop_back();
		}
		text += "\n\nFixed in ";
		text += aCommit;
		text += '.';
		return text;
	}

	// --- The press and its steps ------------------------------------------------------------

	auto begin_feedback_response(const response_plan& aPlan, const std::int64_t aNow) -> feedback_response_record
	{
		auto record = feedback_response_record{ .Plan = feedback_response_identity(aPlan), .Branch = aPlan.Branch, .Commit = aPlan.Commit, .Head = aPlan.Head, .At = aNow };
		if (aPlan.Commit) {
			record.Steps.push_back({ .Kind = response_step_kind::commit });
		}
		if (response_pushes(aPlan)) {
			record.Steps.push_back({ .Kind = response_step_kind::push });
			record.Steps.push_back({ .Kind = response_step_kind::observe });
		}
		for (const auto& reply : aPlan.Replies) {
			if (!reply.HeldBack) {
				record.Steps.push_back({ .Kind     = response_step_kind::reply,
										 .Subject  = reply.Item,
										 .Thread   = reply.Thread,
										 .Draft    = reply.Draft,
										 .Revision = reply.Revision,
										 .Text     = reply.Body,
										 .Fixed    = reply.Fixed,
										 .Seen     = reply.Seen });
			}
		}
		for (const auto& choice : aPlan.Resolve) {
			if (choice.Ticked) {
				record.Steps.push_back({ .Kind = response_step_kind::resolve, .Subject = choice.Name });
			}
		}
		for (const auto& choice : aPlan.Rerequest) {
			if (choice.Ticked) {
				record.Steps.push_back({ .Kind = response_step_kind::request_review, .Subject = choice.Name });
			}
		}
		return record;
	}

	auto next_response_step(const feedback_response_record& aRecord) noexcept -> std::optional<std::size_t>
	{
		for (std::size_t index = 0U; index < aRecord.Steps.size(); ++index) {
			const auto state = aRecord.Steps[index].State;
			if (stops(state)) {
				return std::nullopt;
			}
			if (state == response_step_state::waiting) {
				return index;
			}
		}
		return std::nullopt;
	}

	auto start_response_step(feedback_response_record aRecord, const std::size_t aStep) -> feedback_response_record
	{
		if (aStep < aRecord.Steps.size() && aRecord.Steps[aStep].State == response_step_state::waiting) {
			aRecord.Steps[aStep].State = response_step_state::running;
			aRecord.Steps[aStep].Why.clear();
			aRecord.Steps[aStep].Unknown = false;
		}
		return aRecord;
	}

	auto settle_response_step(feedback_response_record aRecord, const std::size_t aStep, const response_outcome aOutcome, std::string aWhy, std::string aMade) -> feedback_response_record
	{
		if (aStep >= aRecord.Steps.size() || aRecord.Steps[aStep].State != response_step_state::running) {
			return aRecord;
		}
		auto& step = aRecord.Steps[aStep];
		if (aOutcome == response_outcome::done) {
			step.State = response_step_state::done;
			if (step.Kind == response_step_kind::commit) {
				aRecord.Made = std::move(aMade);
			}
			return aRecord;
		}
		step.State   = response_step_state::failed;
		step.Unknown = aOutcome == response_outcome::unknown;
		if (aWhy.size() > maximum_response_why_bytes || !utf8::valid(aWhy)) {
			aWhy.clear();
		}
		step.Why = std::move(aWhy);
		for (auto index = aStep + 1U; index < aRecord.Steps.size(); ++index) {
			if (aRecord.Steps[index].State == response_step_state::waiting) {
				aRecord.Steps[index].State = response_step_state::not_run;
			}
		}
		return aRecord;
	}

	auto response_standing_of(const feedback_response_record& aRecord) noexcept -> response_standing
	{
		if (aRecord.Steps.empty()) {
			return response_standing::none;
		}
		if (std::ranges::any_of(aRecord.Steps, [](const response_step& aStep) { return aStep.State == response_step_state::failed || aStep.State == response_step_state::not_run; })) {
			return std::ranges::any_of(aRecord.Steps, [](const response_step& aStep) { return aStep.State == response_step_state::running; }) ? response_standing::running
																																			  : response_standing::stopped;
		}
		return std::ranges::all_of(aRecord.Steps, [](const response_step& aStep) { return aStep.State == response_step_state::done; }) ? response_standing::published
																																	   : response_standing::running;
	}

	auto response_holds_reread(const feedback_response_record& aRecord) noexcept -> bool
	{
		return std::ranges::any_of(aRecord.Steps, [](const response_step& aStep) {
			return aStep.State == response_step_state::running
				&& (aStep.Kind == response_step_kind::reply || aStep.Kind == response_step_kind::resolve || aStep.Kind == response_step_kind::request_review);
		});
	}

	auto response_needs_read(const feedback_response_record& aRecord) noexcept -> bool
	{
		return std::ranges::any_of(aRecord.Steps, [](const response_step& aStep) { return aStep.State == response_step_state::failed && aStep.Unknown; });
	}

	auto response_head(const feedback_response_record& aRecord) noexcept -> std::string_view
	{
		return aRecord.Commit ? aRecord.Made : aRecord.Head;
	}

	void follow_response_replies(feedback_response_record& aRecord, const std::string_view aHead, const std::span<const thread_reply_carry> aCarried) noexcept
	{
		if (aHead.empty() || response_head(aRecord) != aHead || !std::ranges::any_of(aRecord.Steps, [](const response_step& aStep) {
				return aStep.Kind == response_step_kind::observe && aStep.State == response_step_state::running;
			})) {
			return;
		}
		for (auto& step : aRecord.Steps) {
			if (step.Kind != response_step_kind::reply || step.State != response_step_state::waiting) {
				continue;
			}
			const auto found = std::ranges::find(aCarried, step.Draft, &thread_reply_carry::Previous);
			if (found != aCarried.end() && found->Revision == step.Revision && found->Current > found->Previous) {
				step.Draft    = found->Current;
				step.Revision = 1U;
			}
		}
	}

	auto response_reply_pending_read(const response_step& aStep) noexcept -> bool
	{
		return aStep.Kind == response_step_kind::reply && aStep.State == response_step_state::failed && aStep.Unknown;
	}

	auto response_thread_current(const response_step& aStep, std::span<const feedback_thread_input> aThreads) noexcept -> bool
	{
		const auto thread = std::ranges::find(aThreads, aStep.Thread, &feedback_thread_input::Id);
		if (thread == aThreads.end() || aStep.Seen.empty()) {
			return false;
		}
		const auto latest = std::find_if_not(thread->Posts.rbegin(), thread->Posts.rend(), [](const feedback_post_input& aPost) { return aPost.Deleted; });
		return latest != thread->Posts.rend() && latest->Id == aStep.Seen;
	}

	auto observed_response_reply(const response_step& aStep, std::span<const feedback_thread_input> aThreads, std::string_view aViewer, std::string_view aMade) -> bool
	{
		if (!response_reply_pending_read(aStep) || aStep.Seen.empty() || aViewer.empty()) {
			return false;
		}
		const auto thread = std::ranges::find(aThreads, aStep.Thread, &feedback_thread_input::Id);
		if (thread == aThreads.end()) {
			return false;
		}
		const auto seen = std::ranges::find(thread->Posts, aStep.Seen, &feedback_post_input::Id);
		if (seen == thread->Posts.end()) {
			return false;
		}
		const auto text = response_reply_text(aStep.Text, aStep.Fixed, aMade);
		return std::any_of(seen + 1, thread->Posts.end(), [&](const feedback_post_input& aPost) {
			return !aPost.Deleted && !aPost.Id.empty() && aPost.Id != aStep.Seen && aPost.Author == aViewer && aPost.Body == text;
		});
	}

	auto resume_feedback_response(feedback_response_record aRecord, const std::optional<response_observed>& aObserved)
		-> std::expected<feedback_response_record, response_resume_refusal>
	{
		if (response_standing_of(aRecord) != response_standing::stopped) {
			return std::unexpected{ response_resume_refusal::nothing };
		}
		if (response_needs_read(aRecord) && !aObserved) {
			return std::unexpected{ response_resume_refusal::read_first };
		}
		const auto found = [](const std::vector<std::string>& aNames, const std::string_view aName) { return std::ranges::find(aNames, aName) != aNames.end(); };
		for (auto& step : aRecord.Steps) {
			// A previously observed head may have moved while stopped.
			if (step.State == response_step_state::done && step.Kind != response_step_kind::observe) {
				continue;
			}
			auto done = false;
			if (aObserved) {
				switch (step.Kind) {
				case response_step_kind::commit:         done = !aRecord.Made.empty(); break;
				case response_step_kind::push:
				case response_step_kind::observe:        done = !response_head(aRecord).empty() && aObserved->PullRequestHead == response_head(aRecord); break;
				case response_step_kind::reply:          done = response_reply_pending_read(step) && found(aObserved->Replied, step.Subject); break;
				case response_step_kind::resolve:        done = found(aObserved->Resolved, step.Subject); break;
				case response_step_kind::request_review: done = found(aObserved->Requested, step.Subject); break;
				}
			}
			if (!done && step.Kind == response_step_kind::reply && aObserved) {
				// Only the reply the press authorized is sent: an edit, a
				// discard or a post by other means since needs a new press.
				const auto current = std::ranges::find(aObserved->Drafts, step.Draft, &response_reply_input::Draft);
				if (current == aObserved->Drafts.end() || current->HeldBack || current->Thread != step.Thread || (current->Body != step.Text && current->Body != response_reply_text(step.Text, step.Fixed, aRecord.Made))) {
					return std::unexpected{ response_resume_refusal::changed };
				}
				// A failed publish returns the same words to drafting at a
				// newer revision. Bind the retry to it, with the suffix at
				// most once even if the first attempt already saved it.
				step.Revision = current->Revision;
				if (current->Body != step.Text) {
					step.Text  = current->Body;
					step.Fixed = false;
				}
			}
			step.State   = done ? response_step_state::done : response_step_state::waiting;
			step.Unknown = false;
			step.Why.clear();
		}
		return aRecord;
	}

	// --- After publishing -------------------------------------------------------------------

	namespace {
		/// `aAwaiting`: the read lists the item as waiting on the reviewer,
		/// its latest comment the author's (the reply posted).
		auto done_as(const local_draft& aDraft, const feedback_item& aItem, const bool aAwaiting) -> bool
		{
			if (!aDraft.FeedbackResponse || aItem.NewReply) {
				return false;
			}
			// Read again, the conversation ends with the reply posted (it waits
			// on the reviewer); before that read, nothing is newer than what
			// was seen.
			return std::ranges::any_of(aDraft.FeedbackResponse->Steps, [&aItem, aAwaiting](const response_step& aStep) {
				return aStep.Kind == response_step_kind::reply && aStep.State == response_step_state::done && aStep.Subject == aItem.Id
					&& (aAwaiting || aStep.Seen.empty() || aStep.Seen == aItem.Latest);
			});
		}
	} // namespace

	auto response_done(const local_draft& aDraft, const feedback_item& aItem) -> bool { return done_as(aDraft, aItem, false); }

	auto apply_feedback_response(feedback_list aList, const local_draft& aDraft) -> feedback_list
	{
		if (!aDraft.FeedbackResponse) {
			return aList;
		}
		const auto take = [&aList, &aDraft](std::vector<feedback_item>& aFrom, const bool aAwaiting) {
			for (auto item = aFrom.begin(); item != aFrom.end();) {
				if (done_as(aDraft, *item, aAwaiting)) {
					aList.Done.push_back(std::move(*item));
					item = aFrom.erase(item);
				} else {
					++item;
				}
			}
		};
		take(aList.Items, false);
		take(aList.Awaiting, true);
		return aList;
	}

	// --- On the draft -----------------------------------------------------------------------

	auto valid(const feedback_response_record& aRecord) -> bool
	{
		const auto commitOk = [](const response_commit& aCommit) {
			const auto pathOk = [](const std::string& aPath) { return !aPath.empty() && text_ok(aPath, maximum_feedback_identity_bytes); };
			return text_ok(aCommit.Subject, maximum_response_why_bytes) && text_ok(aCommit.Description, maximum_response_reply_bytes) && !aCommit.Files.empty()
				&& aCommit.Files.size() <= maximum_response_files && aCommit.LeftOut.size() <= maximum_response_files && std::ranges::all_of(aCommit.Files, pathOk)
				&& std::ranges::all_of(aCommit.LeftOut, pathOk);
		};
		const auto stepOk = [](const response_step& aStep) {
			return text_ok(aStep.Subject, maximum_feedback_identity_bytes) && text_ok(aStep.Thread, maximum_feedback_identity_bytes) && text_ok(aStep.Text, maximum_response_reply_bytes)
				&& text_ok(aStep.Seen, maximum_feedback_identity_bytes) && text_ok(aStep.Why, maximum_response_why_bytes)
				&& (aStep.Kind != response_step_kind::reply || (feedback_item_kind_of(aStep.Subject) == feedback_item_kind::conversation && aStep.Draft != 0U));
		};
		return text_ok(aRecord.Plan, 64U) && text_ok(aRecord.Branch, maximum_feedback_identity_bytes) && text_ok(aRecord.Made, 64U) && text_ok(aRecord.Head, 64U) && (!aRecord.Commit || commitOk(*aRecord.Commit))
			&& aRecord.Steps.size() <= maximum_response_steps && std::ranges::all_of(aRecord.Steps, stepOk);
	}

	auto encode_feedback_response(const feedback_response_record& aRecord) -> std::string
	{
		if (!valid(aRecord)) {
			return { };
		}
		auto wire = detail::wire_feedback_response{ .Plan = aRecord.Plan, .Branch = aRecord.Branch, .Made = aRecord.Made, .At = aRecord.At, .Head = aRecord.Head };
		if (aRecord.Commit) {
			wire.Commit = wire_commit(*aRecord.Commit);
		}
		for (const auto& step : aRecord.Steps) {
			wire.Steps.push_back({ .Kind     = std::string{ stable_name(step.Kind) },
								   .State    = std::string{ stable_name(step.State) },
								   .Subject  = step.Subject,
								   .Thread   = step.Thread,
								   .Draft    = step.Draft,
								   .Revision = step.Revision,
								   .Text     = step.Text,
								   .Fixed    = step.Fixed,
								   .Seen     = step.Seen,
								   .Why      = step.Why,
								   .Unknown  = step.Unknown });
		}
		auto text = std::string{ };
		if (glz::write_json(wire, text)) {
			return { };
		}
		return text;
	}

	auto decode_feedback_response(const std::string_view aText) -> std::optional<feedback_response_record>
	{
		auto wire = detail::wire_feedback_response{ };
		if (glz::read<record_options>(wire, aText)) {
			return std::nullopt;
		}
		auto record = feedback_response_record{ .Plan = std::move(wire.Plan), .Branch = std::move(wire.Branch), .Made = std::move(wire.Made), .Head = std::move(wire.Head), .At = wire.At };
		if (wire.Commit) {
			record.Commit = response_commit{ .Subject     = std::move(wire.Commit->Subject),
											 .Description = std::move(wire.Commit->Description),
											 .Files       = std::move(wire.Commit->Files),
											 .LeftOut     = std::move(wire.Commit->LeftOut) };
		}
		for (auto& step : wire.Steps) {
			const auto kind  = parse(step_kinds, step.Kind);
			const auto state = parse(step_states, step.State);
			if (!kind || !state) {
				return std::nullopt;
			}
			// A step running when the draft was written was cut off: its
			// answer is not known, so GitHub is read before it is sent again.
			const auto cut = *state == response_step_state::running;
			record.Steps.push_back({ .Kind     = *kind,
									 .State    = cut ? response_step_state::failed : *state,
									 .Subject  = std::move(step.Subject),
									 .Thread   = std::move(step.Thread),
									 .Draft    = step.Draft,
									 .Revision = step.Revision,
									 .Text     = std::move(step.Text),
									 .Fixed    = step.Fixed,
									 .Seen     = std::move(step.Seen),
									 .Why      = std::move(step.Why),
									 .Unknown  = step.Unknown || cut });
		}
		// A saved prefix may end between two effects. Nothing is running in
		// the new process, so require an explicit Resume even for that gap.
		if (const auto next = next_response_step(record); next && response_standing_of(record) == response_standing::running) {
			record = start_response_step(std::move(record), *next);
			record = settle_response_step(std::move(record), *next, response_outcome::failed, "Publication was interrupted before this step.");
		}
		if (!valid(record)) {
			return std::nullopt;
		}
		return record;
	}

	auto record_feedback_response(const local_draft& aDraft, const std::uint64_t aExpectedVersion, feedback_response_record aRecord, const std::int64_t aNow)
		-> std::expected<local_draft, draft_refusal>
	{
		if (aDraft.Version != aExpectedVersion) {
			return std::unexpected{ draft_refusal::stale };
		}
		if (!valid(aRecord)) {
			return std::unexpected{ draft_refusal::invalid };
		}
		auto draft = aDraft;
		++draft.Version;
		draft.Updated          = std::max(draft.Updated, aNow);
		draft.FeedbackResponse = std::move(aRecord);
		return draft;
	}
} // namespace bpr::core
