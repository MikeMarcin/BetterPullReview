#ifndef BPR_SQLITE_AGENT_SETUP_STORE_HPP
#define BPR_SQLITE_AGENT_SETUP_STORE_HPP

#include "bpr/application/agent_configuration_exchange.hpp"
#include "bpr/application/agent_conversation.hpp"
#include "bpr/application/agent_finding_card_host.hpp"
#include "bpr/application/agent_queue_host.hpp"
#include "bpr/application/agent_setup_preferences.hpp"
#include "bpr/application/clone_link_host.hpp"
#include "bpr/application/finding_edit_host.hpp"
#include "bpr/application/native_agent_session.hpp"
#include "bpr/application/prompt_macro_host.hpp"
#include "bpr/application/prompt_turn_name_host.hpp"
#include "bpr/application/review_skill_host.hpp"

#include <filesystem>
#include <memory>

namespace bpr::adapters::sqlite {
	/// \brief [[BPR-1749]], RFC-BPR-0092. A profile's agent setup
	/// preferences in `agent-setup.sqlite3` under its state root: the chosen
	/// agent, the Codex and plain-text harness programs and Codex's protocol.
	///
	/// \details One owner-private file, opened for each read and write like the
	/// diagnostic preferences store. It holds identities and paths only; no
	/// column could hold a credential, token or environment value. A row that
	/// does not read back as valid is reported as defaults rather than
	/// trusted. Settings resets clear it with the other settings stores.
	[[nodiscard]] auto make_agent_setup_store(const std::filesystem::path& aRoot) -> std::unique_ptr<application::agent_setup_store_port>;
	/// \brief [[BPR-2254]]. Where that file is under `aRoot`, to name it when
	/// it cannot be read. Opens nothing.
	[[nodiscard]] auto agent_setup_store_file(const std::filesystem::path& aRoot) -> std::filesystem::path;
	/// \brief [[BPR-2377]]. Where BetterPullReview's agent conversations are kept
	/// (`agent-sessions.sqlite3`), apart from the agent setup. Opens nothing.
	[[nodiscard]] auto agent_sessions_store_file(const std::filesystem::path& aRoot) -> std::filesystem::path;
	/// \brief [[BPR-2377]]. Opens the conversations store, which moves an
	/// earlier build's conversation tables out of `agent-setup.sqlite3`
	/// first (a stopped move finishes here). Answers whether it is ready.
	[[nodiscard]] auto prepare_agent_sessions_store(const std::filesystem::path& aRoot) -> bool;
	/// \brief [[BPR-2377]]. Forgets every chat's queued follow-ups (the
	/// agent queues kept with the agent setup), as clearing Agent sessions
	/// does; a profile with no agent setup store has none. Answers whether
	/// none is left.
	[[nodiscard]] auto clear_agent_queues(const std::filesystem::path& aRoot) -> bool;

	/// \brief [[BPR-1750]], RFC-BPR-0092 D2. The same file's clone
	/// folders (at most `core::maximum_clone_folders`, in order) and repository
	/// links (at most 1,000), each a folder path, a remote name and a private
	/// copy flag; no URL or credential is stored.
	[[nodiscard]] auto make_clone_link_store(const std::filesystem::path& aRoot) -> std::unique_ptr<application::clone_link_store_port>;

	/// \brief [[BPR-1752]], RFC-BPR-0092 D1. The same file's edited copy
	/// of the review skill: its text (at most `core::maximum_review_skill_bytes`),
	/// the built-in version and SHA-256 it came from, and the version Keep mine
	/// was chosen for. A row that does not read back whole is reported as no
	/// copy. Settings resets remove it with the rest of the file.
	[[nodiscard]] auto make_review_skill_store(const std::filesystem::path& aRoot) -> std::unique_ptr<application::review_skill_store_port>;

	/// \brief [[BPR-1753]], owner decision (b) 2026-10-23. The same
	/// file's conversations: for each pull request (host, owner, name and
	/// number) its turns in order, at most `application::maximum_conversation_turns`,
	/// each text at most `application::maximum_conversation_text_bytes`, and at
	/// most `application::maximum_conversations` pull requests, the least
	/// recently written going first. A conversation that does not read back
	/// whole is reported as none. Settings resets remove it with the file.
	[[nodiscard]] auto make_agent_conversation_store(const std::filesystem::path& aRoot) -> std::unique_ptr<application::agent_conversation_store_port>;
	/// \brief Owner report 2026-11-10, after BPR-2052. The same file's
	/// finding card dispositions: for each card of a stored answer (the
	/// SHA-256 of its findings block and its ordinal) whether it was drafted,
	/// saved as a note (and which), dismissed or refused (and why), at most
	/// `core::maximum_remembered_finding_cards`, the least recently changed
	/// going first. An open card has no row. Settings resets remove it with
	/// the file.
	[[nodiscard]] auto make_agent_finding_card_store(const std::filesystem::path& aRoot) -> std::unique_ptr<application::agent_finding_card_store_port>;
	/// \brief [[BPR-2465]]. The same file's finding edits: for each finding
	/// of a stored answer (the SHA-256 of its findings block or of its report,
	/// and its ordinal) what a person applied over the agent's own text: its
	/// label, title, explanation and place, and its comment's words and
	/// place, each absent where it is as the agent wrote it. At most
	/// `core::maximum_remembered_finding_edits`, the least recently changed
	/// going first. A finding with no edit has no row. Settings resets remove
	/// it with the file.
	[[nodiscard]] auto make_finding_edit_store(const std::filesystem::path& aRoot) -> std::unique_ptr<application::finding_edit_store_port>;
	/// \brief RFC-BPR-0125 (AC07). The same file's turn names: the name each
	/// suggested prompt's turn was sent under, by its question, at most
	/// `core::maximum_prompt_turn_names`, the least recently sent going first.
	/// A row that does not read back valid is left out. Settings resets remove
	/// it with the file.
	[[nodiscard]] auto make_prompt_turn_name_store(const std::filesystem::path& aRoot) -> std::unique_ptr<application::prompt_turn_name_store_port>;
	/// \brief RFC-BPR-0125 milestone 3 ([[BPR-2146]]) and RFC-BPR-0128. The
	/// same file's suggested prompts: changes to built-ins, the reviewer's own,
	/// each place's order and the set's revision. A write from an older
	/// revision changes nothing; a row a newer build wrote is kept. Settings
	/// resets remove it with the file.
	/// \brief RFC-BPR-0126 ([[BPR-2151]]). The same file's queues, one a
	/// session, each written whole.
	[[nodiscard]] auto make_agent_queue_store(const std::filesystem::path& aRoot) -> std::unique_ptr<application::agent_queue_store_port>;
	[[nodiscard]] auto make_prompt_macro_store(const std::filesystem::path& aRoot) -> std::unique_ptr<application::prompt_macro_store_port>;
	/// \brief [[BPR-2016]], RFC-BPR-0107. What an agent and prompt import
	/// changes: this file's agent list, edited review skill and each writing
	/// hook's written-against version, and the hooks in the profile's
	/// workbench settings. An import writes both files all or nothing: the
	/// hooks it replaces are journalled here first, and `recover` undoes a
	/// write a crash left half done. Settings resets remove it with the file.
	[[nodiscard]] auto make_agent_configuration_store(const std::filesystem::path& aRoot) -> std::unique_ptr<application::agent_configuration_store_port>;
	/// \brief Native ownership in the same private profile catalog, with no environment or credential fields.
	[[nodiscard]] auto make_native_agent_session_store(const std::filesystem::path& aRoot) -> std::unique_ptr<application::native_agent_session_store_port>;
} // namespace bpr::adapters::sqlite

#endif
