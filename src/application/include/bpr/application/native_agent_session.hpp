#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_NATIVE_AGENT_SESSION_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_NATIVE_AGENT_SESSION_HPP

#include "bpr/application/agent_conversation.hpp"
#include "bpr/application/agent_workspace.hpp"
#include "bpr/core/agent_cost.hpp"
#include "bpr/core/review_queue.hpp"

#include <atomic>
#include <cstdint>
#include <expected>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <semaphore>
#include <string>
#include <vector>

namespace bpr::application {
	[[nodiscard]] auto native_pull_request_scope(const core::pull_request_authority&) -> std::string;

	/// [[BPR-2101]]. A Home row plus the authenticated numeric viewer.
	struct agent_file_owner
	{
		core::pull_request_ref  Ref;
		core::github_account_id Account;
	};

	[[nodiscard]] auto native_scope_key(const core::pull_request_authority&, const std::string&, const std::string&) -> std::string;

	/// \brief Durable host state, separate from window and invocation identities.
	/// Handles and workspace ownership never enter ordinary diagnostic metadata.
	struct native_agent_session
	{
		std::string                  Id;
		std::string                  Scope;
		std::string                  Configuration;
		core::agent_revision_binding Binding;
		std::string                  Handle;
		/// Exact PR/source workspace key, attached only while an explicit turn owns its lease.
		std::string                          WorkspaceKey;
		std::optional<owned_agent_workspace> Workspace;
		std::uint64_t                        Turn     = 2U;
		std::uint64_t                        Revision = 0U;
		/// Written before submission; a crash here is uncertain, never a retry.
		bool Pending = false;
		/// Saved history only, after the owner's departure cleanup.
		bool        Retired = false;
		bool        Replay  = false;
		std::string ReplaySource;
		/// [[BPR-1999]]. What the conversation has cost, and the runtime's
		/// last figure for the session it resumes.
		core::agent_cost_ledger Cost;
		/// RFC-BPR-0096, owner continue-at-latest amendment. The head it was
		/// at before another conversation's turn moved their shared checkout
		/// to `Binding`'s; its own next turn is told, then it is forgotten.
		std::optional<core::git_commit_oid> MovedFrom;
		/// RFC-BPR-0131 ([[BPR-2427]]). The review scope its first
		/// Antigravity turn ran in. It never changes: a turn in another scope
		/// is refused, and starting in one takes a new conversation.
		std::optional<core::agent_review_scope> ReviewScope;
	};

	enum class native_agent_storage_failure { unavailable,
											  capacity,
											  conflict };

	/// \brief [[BPR-2293]]. One retained workspace the catalog records, once
	/// however many conversations hold it.
	struct retained_workspace_record
	{
		owned_agent_workspace Workspace;
		/// The pull request workspace keys (`agent_workspace_key`) that lead to
		/// it; a turn on it holds one of their leases.
		std::vector<std::string> Keys;
		/// Every conversation sharing this folder, including legacy holders
		/// with no workspace key. Pending turns keep the whole tree.
		std::vector<std::string> Scopes;
		std::vector<std::string> Conversations;
		bool                     Pending = false;
		/// When a turn last stored a conversation holding it, in seconds since
		/// the epoch; none for a workspace kept before this was recorded.
		std::optional<std::int64_t> LastUse;
		/// No selected conversation reaches it: each conversation of its pull
		/// request that is selected now is at another base or head, or none is.
		bool Ended = false;
	};

	/// \brief [[BPR-2377]]. What the catalog holds about one conversation
	/// before it is deleted.
	struct native_agent_session_removal
	{
		/// It is in the catalog under the scope asked about.
		bool Found = false;
		/// Its retained workspace, if it holds one.
		std::optional<owned_agent_workspace> Workspace;
		/// The pull request workspace keys (`agent_workspace_key`) that lead
		/// to it; a turn on it holds one of their leases.
		std::vector<std::string> Keys;
		/// Other conversations, and the pull request's kept workspace, that
		/// hold the same retained workspace.
		std::size_t OtherHolders = 0U;
		/// Of those, the kept workspace: no conversation's, so a move of the
		/// checkout is refused while it is recorded on the same tree.
		std::size_t KeptHolders = 0U;
	};

	/// \brief [[BPR-2293]]. The turn lease that guards one retained workspace by
	/// its path, beside its pull request key: a workspace kept before its key
	/// was recorded is still guarded.
	[[nodiscard]] inline auto agent_workspace_path_lease(const std::string& aPath) -> std::string
	{
		return "workspace-path:" + aPath;
	}

	/// \brief Nonblocking turn ownership for one shared source tree, across profile windows.
	class agent_workspace_turn_lease
	{
	public:
		explicit agent_workspace_turn_lease(std::shared_ptr<std::binary_semaphore> aMutex)
			: Mutex{ std::move(aMutex) }
			, Locked{ Mutex->try_acquire() }
		{ }
		[[nodiscard]] auto owns_lock() const noexcept -> bool { return Locked; }
		~agent_workspace_turn_lease()
		{
			if (Locked) {
				Mutex->release();
			}
		}
		agent_workspace_turn_lease(const agent_workspace_turn_lease&)                    = delete;
		auto operator=(const agent_workspace_turn_lease&) -> agent_workspace_turn_lease& = delete;

	private:
		std::shared_ptr<std::binary_semaphore> Mutex;
		bool                                   Locked;
	};

	/// A departed PR leaves a readable transcript without native continuation.
	enum class workspace_loss { replace_on_demand,
								retire_conversations };

	/// \brief Effect-lane catalog. compare-before-write serializes BPR windows.
	class native_agent_session_store_port
	{
	public:
		virtual ~native_agent_session_store_port() = default;
		/// \brief The profile owns one catalog; a busy tree refuses before any send or mutation.
		[[nodiscard]] auto try_lock_workspace(const std::string& aKey) -> std::unique_ptr<agent_workspace_turn_lease>
		{
			std::scoped_lock lock{ WorkspaceLocksMutex };
			std::erase_if(WorkspaceLocks, [](const auto& aEntry) { return aEntry.second.expired(); });
			auto mutex = WorkspaceLocks[aKey].lock();
			if (!mutex) {
				mutex                = std::make_shared<std::binary_semaphore>(1);
				WorkspaceLocks[aKey] = mutex;
			}
			auto lease = std::make_unique<agent_workspace_turn_lease>(std::move(mutex));
			return lease->owns_lock() ? std::move(lease) : nullptr;
		}
		/// [[BPR-2101]]. A pending tour proposal pins its originating chat
		/// until the last window has decided or put away the proposal.
		[[nodiscard]] auto protect_proposal(const std::string& aConversation) -> std::shared_ptr<const std::string>
		{
			const auto lock = std::scoped_lock{ WorkspaceLocksMutex };
			std::erase_if(Proposals, [](const auto& aEntry) { return aEntry.second.expired(); });
			auto& held = Proposals[aConversation];
			if (auto prior = held.lock()) {
				return prior;
			}
			auto token = std::make_shared<const std::string>(aConversation);
			held       = token;
			return token;
		}

		[[nodiscard]] auto has_proposal(const std::string& aConversation) -> bool
		{
			const auto lock  = std::scoped_lock{ WorkspaceLocksMutex };
			const auto found = Proposals.find(aConversation);
			return found != Proposals.end() && !found->second.expired();
		}

		/// \brief Looks up shared files without importing another conversation's handle or prose.
		/// A different legacy tree is a conflict, never a silent native-session workdir change.
		[[nodiscard]] virtual auto shared_workspace(const std::string&, const native_agent_session&)
			-> std::expected<std::optional<owned_agent_workspace>, native_agent_storage_failure> = 0;
		[[nodiscard]] virtual auto select(const std::string& aScope, const std::string& aConfiguration,
										  const core::agent_revision_binding& aBinding, bool aStartAtCurrentRevision = false)
			-> std::expected<native_agent_session, native_agent_storage_failure> = 0;
		/// \brief Observes selected metadata without creating a generation or inference.
		[[nodiscard]] virtual auto find(const std::string&, const std::string&, const core::agent_revision_binding&)
			-> std::expected<std::optional<native_agent_session>, native_agent_storage_failure> = 0;
		/// Explicit selection/admission. Empty ID starts fresh; unused generations are reused.
		[[nodiscard]] virtual auto choose(const std::string&, const std::string&, const core::agent_revision_binding&, const std::string&)
			-> std::expected<native_agent_session, native_agent_storage_failure> { return std::unexpected(native_agent_storage_failure::unavailable); }
		[[nodiscard]] virtual auto history(const std::string&, const std::string&, const std::string& = { })
			-> std::expected<native_agent_history_projection, native_agent_storage_failure> { return std::unexpected(native_agent_storage_failure::unavailable); }
		/// Explicit prose-only generation. Source identity and original state are preserved.
		[[nodiscard]] virtual auto replay(const std::string&, const std::string&, const core::agent_revision_binding&, const std::string&)
			-> std::expected<native_agent_session, native_agent_storage_failure> { return std::unexpected(native_agent_storage_failure::unavailable); }
		/// Appends only to the originating generation, independently of the selected pointer.
		[[nodiscard]] virtual auto append(const std::string&, const agent_conversation_turn&) -> bool { return false; }
		/// Updates the caller's revision on success; failure preserves its prior identity.
		[[nodiscard]] virtual auto store(native_agent_session& aSession) -> bool = 0;
		/// \brief Records that \p aSession's workspace moved (RFC-BPR-0096,
		/// owner continue-at-latest amendment, 2026-11-24): its `Binding` (base,
		/// head and epochs), its `Workspace`'s marker and identities, and the
		/// pull request key `WorkspaceKey` that leads to it now, in one
		/// revision. The old keys no longer lead to it. Every other
		/// conversation on the same checkout is rebound to the same binding
		/// in that revision and keeps the head it was at as its `MovedFrom`
		/// (owner, 2026-11-24: "a session in the same PR? yes single
		/// checkout"); nothing is sent to it. Refused when the revision
		/// changed, or when the pull request's kept workspace is the same
		/// tree. Updates the caller's revision on success.
		[[nodiscard]] virtual auto move_conversation(native_agent_session& aSession) -> bool
		{
			static_cast<void>(aSession);
			return false;
		}
		/// \brief RFC-BPR-0096, owner continue-at-latest amendment. The
		/// conversation \p aId's turn told it that its checkout moved: it
		/// forgets its `MovedFrom`. Answers whether it was written.
		[[nodiscard]] virtual auto acknowledge_move(const std::string& aId) -> bool
		{
			static_cast<void>(aId);
			return false;
		}
		/// [[BPR-2101]]. Bind a Home row to its accepted authority. Only
		/// idle sessions without retained files may become transcript-only.
		[[nodiscard]] virtual auto remember_pull_request(const agent_file_owner&, const core::pull_request_authority&) -> bool { return false; }
		[[nodiscard]] virtual auto pull_request_scope(const agent_file_owner&) -> std::optional<std::string> { return std::nullopt; }
		[[nodiscard]] virtual auto idle_conversations(const std::string&) -> std::optional<std::vector<std::string>> { return std::nullopt; }
		[[nodiscard]] virtual auto retire_conversation(const std::string&, const std::string&) -> bool { return false; }

		/// \brief [[BPR-2293]]. Every retained workspace a conversation holds,
		/// each once.
		[[nodiscard]] virtual auto retained_workspaces() -> std::expected<std::vector<retained_workspace_record>, native_agent_storage_failure>
		{
			return std::unexpected(native_agent_storage_failure::unavailable);
		}
		/// \brief [[BPR-2293]]. Clears \p aWorkspace from every conversation
		/// that holds it, and its pull request keys, in one revision: its
		/// conversations' next turns make a fresh one unless a departure
		/// retires their native handles in the same write.
		[[nodiscard]] virtual auto forget_workspace(const owned_agent_workspace& aWorkspace, workspace_loss = workspace_loss::replace_on_demand) -> bool
		{
			static_cast<void>(aWorkspace);
			return false;
		}
		/// \brief [[BPR-2345]]. Keeps \p aWorkspace, which Agent setup's check
		/// made for \p aBinding, as the pull request's retained workspace under
		/// \p aKey (`agent_workspace_key`) before any conversation holds it:
		/// `shared_workspace` answers it to the first turn, which reattaches
		/// it, and `retained_workspaces` lists it for expiry. Answers false,
		/// and keeps nothing, when a conversation already holds a workspace
		/// under the key, another is kept there, or it could not be written;
		/// the caller then removes its own.
		[[nodiscard]] virtual auto keep_workspace(const std::string& aKey, const core::agent_revision_binding& aBinding, const owned_agent_workspace& aWorkspace) -> bool
		{
			static_cast<void>(aKey);
			static_cast<void>(aBinding);
			static_cast<void>(aWorkspace);
			return false;
		}
		/// \brief [[BPR-2377]]. Gives the conversation \p aId in \p aScope the
		/// name \p aName (already tidied by `core::tidy_agent_session_name`);
		/// an empty name removes it. Answers whether it was written.
		[[nodiscard]] virtual auto rename(const std::string& aScope, const std::string& aId, const std::string& aName) -> bool
		{
			static_cast<void>(aScope);
			static_cast<void>(aId);
			static_cast<void>(aName);
			return false;
		}
		/// \brief Stores a tidied title for the exact conversation and backend
		/// handle. An empty title clears it. Reports whether the catalog changed.
		[[nodiscard]] auto set_reported_title(const std::string& aId, const std::string& aHandle, const std::string& aTitle) -> bool
		{
			if (!write_reported_title(aId, aHandle, aTitle)) {
				return false;
			}
			TitleRevision.fetch_add(1U, std::memory_order_release);
			return true;
		}
		/// \brief Allows History to notice a title reported between turns.
		[[nodiscard]] auto title_revision() const noexcept -> std::uint64_t
		{
			return TitleRevision.load(std::memory_order_acquire);
		}
		/// \brief [[BPR-2377]]. What deleting \p aId in \p aScope would touch.
		[[nodiscard]] virtual auto removal(const std::string& aScope, const std::string& aId) -> std::expected<native_agent_session_removal, native_agent_storage_failure>
		{
			static_cast<void>(aScope);
			static_cast<void>(aId);
			return std::unexpected(native_agent_storage_failure::unavailable);
		}
		/// \brief [[BPR-2377]]. Forgets the conversation \p aId in \p aScope:
		/// its turns, name, cost, replay source and selection, in one
		/// revision. A workspace key that led to it leads to another
		/// conversation holding the same workspace, or to none. The
		/// workspace's files are the caller's. Answers whether it was written.
		[[nodiscard]] virtual auto erase(const std::string& aScope, const std::string& aId) -> bool
		{
			static_cast<void>(aScope);
			static_cast<void>(aId);
			return false;
		}
		/// \brief [[BPR-2377]]. Forgets every conversation, native and
		/// earlier, with its transcript, name, cost, selection, finding card
		/// states and kept workspace records; agent setup stays. Answers
		/// whether it was written.
		[[nodiscard]] virtual auto erase_all() -> bool { return false; }

	protected:
		[[nodiscard]] virtual auto write_reported_title(const std::string&, const std::string&, const std::string&) -> bool { return false; }

	private:
		std::atomic_uint64_t                                        TitleRevision{ 0U };
		std::mutex                                                  WorkspaceLocksMutex;
		std::map<std::string, std::weak_ptr<std::binary_semaphore>> WorkspaceLocks;
		std::map<std::string, std::weak_ptr<const std::string>>     Proposals;
	};
}
#endif
