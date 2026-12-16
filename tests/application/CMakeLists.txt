bpr_add_executable(test_release_update_host release_update_application_host_tests.cpp)
target_link_libraries(test_release_update_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_release_update_host)
bpr_enable_warnings(test_release_update_host)
bpr_add_network_isolated_test(NAME application_release_update COMMAND test_release_update_host)

bpr_add_executable(
    test_better_pull_review_application_tests
    host_tests.cpp
)

target_link_libraries(
    test_better_pull_review_application_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_application_tests)
bpr_enable_warnings(test_better_pull_review_application_tests)

bpr_add_network_isolated_test(NAME application_host COMMAND test_better_pull_review_application_tests)

bpr_add_executable(
    test_better_pull_review_review_mutation_application_host_tests
    review_mutation_application_host_tests.cpp
)
target_link_libraries(
    test_better_pull_review_review_mutation_application_host_tests
    PRIVATE
        BetterPullReview::Application
)
target_compile_definitions(
    test_better_pull_review_review_mutation_application_host_tests
    PRIVATE BPR_APPLICATION_TESTING=1
)
bpr_enable_hardening(test_better_pull_review_review_mutation_application_host_tests)
bpr_enable_warnings(test_better_pull_review_review_mutation_application_host_tests)

bpr_add_network_isolated_test(
    NAME application_review_mutation_application_host
    COMMAND test_better_pull_review_review_mutation_application_host_tests
)

bpr_add_executable(
    test_better_pull_review_designated_review_authority_bootstrap_tests
    designated_review_authority_bootstrap_tests.cpp
)
target_link_libraries(
    test_better_pull_review_designated_review_authority_bootstrap_tests
    PRIVATE
        BetterPullReview::Application
)
target_include_directories(
    test_better_pull_review_designated_review_authority_bootstrap_tests
    PRIVATE
        "${PROJECT_SOURCE_DIR}/src/application/src"
)
target_compile_definitions(
    test_better_pull_review_designated_review_authority_bootstrap_tests
    PRIVATE BPR_APPLICATION_TESTING=1
)
bpr_enable_hardening(
    test_better_pull_review_designated_review_authority_bootstrap_tests
)
bpr_enable_warnings(
    test_better_pull_review_designated_review_authority_bootstrap_tests
)
bpr_add_network_isolated_test(
    NAME application_designated_review_authority_bootstrap
    COMMAND test_better_pull_review_designated_review_authority_bootstrap_tests
)
set_tests_properties(
    application_designated_review_authority_bootstrap
    PROPERTIES
        PASS_REGULAR_EXPRESSION
            "designated-review-authority-bootstrap-tests:(pass|platform-deferred)"
)
set_tests_properties(
    application_review_mutation_application_host
    PROPERTIES
        PASS_REGULAR_EXPRESSION "review-mutation-application-host-tests:pass"
)

bpr_add_executable(
    test_better_pull_review_application_github_host_tests
    github_application_host_tests.cpp
)

target_link_libraries(
    test_better_pull_review_application_github_host_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_application_github_host_tests)
bpr_enable_warnings(test_better_pull_review_application_github_host_tests)

bpr_add_network_isolated_test(
    NAME application_github_host
    COMMAND test_better_pull_review_application_github_host_tests
)

# [[BPR-1882]]. Parent identity and fallback semantics across reply graphs.
bpr_add_executable(test_github_projection_mapping github_projection_mapping_tests.cpp)
target_link_libraries(test_github_projection_mapping PRIVATE BetterPullReview::Application)
target_include_directories(test_github_projection_mapping PRIVATE "${PROJECT_SOURCE_DIR}/src/application/src")
bpr_enable_hardening(test_github_projection_mapping)
bpr_enable_warnings(test_github_projection_mapping)
bpr_add_network_isolated_test(NAME application_github_projection_mapping COMMAND test_github_projection_mapping)

bpr_add_executable(
    test_better_pull_review_application_anonymous_read_host_tests
    github_anonymous_read_host_tests.cpp
)

target_link_libraries(
    test_better_pull_review_application_anonymous_read_host_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_application_anonymous_read_host_tests)
bpr_enable_warnings(test_better_pull_review_application_anonymous_read_host_tests)

bpr_add_network_isolated_test(
    NAME application_anonymous_read_host
    COMMAND test_better_pull_review_application_anonymous_read_host_tests
)

bpr_add_executable(
    test_better_pull_review_application_anonymous_diff_authority_tests
    anonymous_diff_authority_tests.cpp
)

target_link_libraries(
    test_better_pull_review_application_anonymous_diff_authority_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(
    test_better_pull_review_application_anonymous_diff_authority_tests
)
bpr_enable_warnings(
    test_better_pull_review_application_anonymous_diff_authority_tests
)

bpr_add_network_isolated_test(
    NAME application_anonymous_diff_authority
    COMMAND test_better_pull_review_application_anonymous_diff_authority_tests
)

bpr_add_executable(
    test_better_pull_review_application_github_contract_tests
    github_contract_tests.cpp
)

target_link_libraries(
    test_better_pull_review_application_github_contract_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_application_github_contract_tests)
bpr_enable_warnings(test_better_pull_review_application_github_contract_tests)

bpr_add_network_isolated_test(
    NAME application_github_contract
    COMMAND test_better_pull_review_application_github_contract_tests
)

bpr_add_executable(
    test_better_pull_review_application_github_capability_cache_tests
    github_capability_cache_tests.cpp
)

target_link_libraries(
    test_better_pull_review_application_github_capability_cache_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(
    test_better_pull_review_application_github_capability_cache_tests
)
bpr_enable_warnings(
    test_better_pull_review_application_github_capability_cache_tests
)

bpr_add_network_isolated_test(
    NAME application_github_capability_cache
    COMMAND test_better_pull_review_application_github_capability_cache_tests
)

bpr_add_executable(
    test_better_pull_review_application_github_credential_vault_tests
    github_credential_vault_tests.cpp
)

target_link_libraries(
    test_better_pull_review_application_github_credential_vault_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(
    test_better_pull_review_application_github_credential_vault_tests
)
bpr_enable_warnings(
    test_better_pull_review_application_github_credential_vault_tests
)

bpr_add_network_isolated_test(
    NAME application_github_credential_vault
    COMMAND test_better_pull_review_application_github_credential_vault_tests
)

# [[BPR-1829]]. Credential vault diagnostics records and every sign-in,
# vault and updater failure's line.
bpr_add_executable(test_credential_vault_diagnostics credential_vault_diagnostics_tests.cpp)
target_link_libraries(test_credential_vault_diagnostics PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_credential_vault_diagnostics)
bpr_enable_warnings(test_credential_vault_diagnostics)
bpr_add_network_isolated_test(NAME application_credential_vault_diagnostics COMMAND test_credential_vault_diagnostics)
set_tests_properties(application_credential_vault_diagnostics PROPERTIES PASS_REGULAR_EXPRESSION "credential-vault-diagnostics-tests:pass" TIMEOUT 30)

bpr_add_executable(
    test_better_pull_review_application_git_protocol_v2_tests
    git_protocol_v2_tests.cpp
)

target_link_libraries(
    test_better_pull_review_application_git_protocol_v2_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(
    test_better_pull_review_application_git_protocol_v2_tests
)
bpr_enable_warnings(
    test_better_pull_review_application_git_protocol_v2_tests
)

bpr_add_network_isolated_test(
    NAME application_git_protocol_v2
    COMMAND test_better_pull_review_application_git_protocol_v2_tests
)

bpr_add_executable(
    test_better_pull_review_application_epoch_catalog_contract_tests
    epoch_catalog_contract_tests.cpp
)
target_link_libraries(
    test_better_pull_review_application_epoch_catalog_contract_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(
    test_better_pull_review_application_epoch_catalog_contract_tests
)
bpr_enable_warnings(
    test_better_pull_review_application_epoch_catalog_contract_tests
)

bpr_add_network_isolated_test(
    NAME application_epoch_catalog_contract
    COMMAND test_better_pull_review_application_epoch_catalog_contract_tests
)

bpr_add_executable(
    test_better_pull_review_application_epoch_contract_tests
    epoch_application_contract_tests.cpp
)
target_link_libraries(
    test_better_pull_review_application_epoch_contract_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(
    test_better_pull_review_application_epoch_contract_tests
)
bpr_enable_warnings(
    test_better_pull_review_application_epoch_contract_tests
)

bpr_add_network_isolated_test(
    NAME application_epoch_contract
    COMMAND test_better_pull_review_application_epoch_contract_tests
)

bpr_add_executable(
    test_better_pull_review_application_epoch_host_tests
    epoch_application_host_tests.cpp
)
target_link_libraries(
    test_better_pull_review_application_epoch_host_tests
    PRIVATE
        BetterPullReview::Application
)
target_compile_definitions(
    test_better_pull_review_application_epoch_host_tests
    PRIVATE BPR_APPLICATION_TESTING=1
)
bpr_enable_hardening(
    test_better_pull_review_application_epoch_host_tests
)
bpr_enable_warnings(
    test_better_pull_review_application_epoch_host_tests
)

bpr_add_network_isolated_test(
    NAME application_epoch_host
    COMMAND test_better_pull_review_application_epoch_host_tests
)

if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1179]]
bpr_add_executable(
    test_better_pull_review_application_diff_host_tests
    diff_application_host_tests.cpp
)
target_link_libraries(
    test_better_pull_review_application_diff_host_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_application_diff_host_tests)
bpr_enable_warnings(test_better_pull_review_application_diff_host_tests)

bpr_add_network_isolated_test(
    NAME application_diff_host
    COMMAND test_better_pull_review_application_diff_host_tests
)
endif()

bpr_add_executable(
    test_better_pull_review_application_appearance_host_tests
    appearance_application_host_tests.cpp
)
target_link_libraries(
    test_better_pull_review_application_appearance_host_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_application_appearance_host_tests)
bpr_enable_warnings(test_better_pull_review_application_appearance_host_tests)

bpr_add_network_isolated_test(
    NAME application_appearance_host
    COMMAND test_better_pull_review_application_appearance_host_tests
)

bpr_add_executable(
    test_better_pull_review_application_workbench_host_tests
    workbench_application_host_tests.cpp
)
target_link_libraries(
    test_better_pull_review_application_workbench_host_tests
    PRIVATE
        BetterPullReview::Application
)
target_compile_definitions(
    test_better_pull_review_application_workbench_host_tests
    PRIVATE BPR_APPLICATION_TESTING=1
)
bpr_enable_hardening(test_better_pull_review_application_workbench_host_tests)
bpr_enable_warnings(test_better_pull_review_application_workbench_host_tests)

bpr_add_network_isolated_test(
    NAME application_workbench_host
    COMMAND test_better_pull_review_application_workbench_host_tests
)

bpr_add_executable(
    test_better_pull_review_review_ledger_host_tests
    review_ledger_host_tests.cpp
)
target_link_libraries(
    test_better_pull_review_review_ledger_host_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_review_ledger_host_tests)
bpr_enable_warnings(test_better_pull_review_review_ledger_host_tests)

bpr_add_network_isolated_test(
    NAME application_review_ledger_host
    COMMAND test_better_pull_review_review_ledger_host_tests
)

bpr_add_executable(
    test_better_pull_review_review_mutation_tests
    review_mutation_tests.cpp
)
target_link_libraries(
    test_better_pull_review_review_mutation_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_review_mutation_tests)
bpr_enable_warnings(test_better_pull_review_review_mutation_tests)

bpr_add_network_isolated_test(
    NAME application_review_mutation
    COMMAND test_better_pull_review_review_mutation_tests
)

bpr_add_executable(
    test_better_pull_review_review_synchronization_tests
    review_synchronization_tests.cpp
)
target_link_libraries(
    test_better_pull_review_review_synchronization_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_review_synchronization_tests)
bpr_enable_warnings(test_better_pull_review_review_synchronization_tests)

bpr_add_network_isolated_test(
    NAME application_review_synchronization
    COMMAND test_better_pull_review_review_synchronization_tests
)

bpr_add_executable(
    test_better_pull_review_defect_correlation_tests
    defect_correlation_tests.cpp
)
target_link_libraries(
    test_better_pull_review_defect_correlation_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_defect_correlation_tests)
bpr_enable_warnings(test_better_pull_review_defect_correlation_tests)

bpr_add_network_isolated_test(
    NAME application_defect_correlation
    COMMAND test_better_pull_review_defect_correlation_tests
)

bpr_add_executable(
    test_better_pull_review_review_queue_refresh_tests
    review_queue_refresh_tests.cpp
)
target_link_libraries(
    test_better_pull_review_review_queue_refresh_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_review_queue_refresh_tests)
bpr_enable_warnings(test_better_pull_review_review_queue_refresh_tests)

bpr_add_network_isolated_test(
    NAME application_review_queue_refresh
    COMMAND test_better_pull_review_review_queue_refresh_tests
)

bpr_add_executable(
    test_better_pull_review_review_queue_enrollment_tests
    review_queue_enrollment_tests.cpp
)
target_link_libraries(
    test_better_pull_review_review_queue_enrollment_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_review_queue_enrollment_tests)
bpr_enable_warnings(test_better_pull_review_review_queue_enrollment_tests)

bpr_add_network_isolated_test(
    NAME application_review_queue_enrollment
    COMMAND test_better_pull_review_review_queue_enrollment_tests
)

bpr_add_executable(
    test_better_pull_review_review_queue_notification_tests
    review_queue_notification_tests.cpp
)
target_link_libraries(
    test_better_pull_review_review_queue_notification_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_review_queue_notification_tests)
bpr_enable_warnings(test_better_pull_review_review_queue_notification_tests)

bpr_add_network_isolated_test(
    NAME application_review_queue_notification
    COMMAND test_better_pull_review_review_queue_notification_tests
)

bpr_add_executable(
    test_better_pull_review_agent_workspace_tests
    agent_workspace_tests.cpp
)
target_link_libraries(
    test_better_pull_review_agent_workspace_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_agent_workspace_tests)
bpr_enable_warnings(test_better_pull_review_agent_workspace_tests)

bpr_add_network_isolated_test(
    NAME application_agent_workspace
    COMMAND test_better_pull_review_agent_workspace_tests
)
set_tests_properties(
    application_agent_workspace
    PROPERTIES
        PASS_REGULAR_EXPRESSION "agent-workspace-tests:pass"
)

if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1179]]
bpr_add_executable(
    test_better_pull_review_agent_launch_tests
    agent_launch_tests.cpp
)
target_link_libraries(
    test_better_pull_review_agent_launch_tests
    PRIVATE
        BetterPullReview::Application
)
# "The ungated overload is no longer reachable from the host" is a claim about
# what the host does not call, and no value it returns can show it. The suite
# reads the one translation unit that could call it.
target_compile_definitions(
    test_better_pull_review_agent_launch_tests
    PRIVATE
        "BPR_AGENT_LAUNCH_SOURCE=\"${PROJECT_SOURCE_DIR}/src/application/src/agent_launch.cpp\""
)
bpr_enable_hardening(test_better_pull_review_agent_launch_tests)
bpr_enable_warnings(test_better_pull_review_agent_launch_tests)

bpr_add_network_isolated_test(
    NAME application_agent_launch
    COMMAND test_better_pull_review_agent_launch_tests
)
set_tests_properties(
    application_agent_launch
    PROPERTIES
        PASS_REGULAR_EXPRESSION "agent-launch-tests:pass"
)

# [[BPR-2138]], [[BPR-2139]], [[BPR-2140]], [[BPR-2142]]. The owner's agent
# launch policy of 2026-11-12: session mode per launch path, MCP servers,
# instructions in the system prompt, argument order, failed sign-ins.
bpr_add_executable(test_better_pull_review_agent_launch_policy_tests agent_launch_policy_tests.cpp)
target_link_libraries(test_better_pull_review_agent_launch_policy_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_agent_launch_policy_tests)
bpr_enable_warnings(test_better_pull_review_agent_launch_policy_tests)
bpr_add_network_isolated_test(NAME application_agent_launch_policy COMMAND test_better_pull_review_agent_launch_policy_tests)
set_tests_properties(application_agent_launch_policy PROPERTIES PASS_REGULAR_EXPRESSION "agent-launch-policy-tests:pass")

bpr_add_executable(test_better_pull_review_agent_launch_equivalence_tests agent_launch_equivalence_tests.cpp)
target_link_libraries(test_better_pull_review_agent_launch_equivalence_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_agent_launch_equivalence_tests)
bpr_enable_warnings(test_better_pull_review_agent_launch_equivalence_tests)
bpr_add_network_isolated_test(NAME application_agent_launch_equivalence COMMAND test_better_pull_review_agent_launch_equivalence_tests)
set_tests_properties(application_agent_launch_equivalence PROPERTIES PASS_REGULAR_EXPRESSION "agent-launch-equivalence-tests:pass")

# RFC-BPR-0131 ([[BPR-2424]], [[BPR-2425]]). The Antigravity ACP decoder on
# its own frames.
bpr_add_executable(test_better_pull_review_antigravity_acp_decoder_tests antigravity_acp_decoder_tests.cpp)
target_link_libraries(test_better_pull_review_antigravity_acp_decoder_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_antigravity_acp_decoder_tests)
bpr_enable_warnings(test_better_pull_review_antigravity_acp_decoder_tests)
bpr_add_network_isolated_test(NAME application_antigravity_acp_decoder COMMAND test_better_pull_review_antigravity_acp_decoder_tests)
set_tests_properties(application_antigravity_acp_decoder PROPERTIES PASS_REGULAR_EXPRESSION "antigravity-acp-decoder-tests:pass")

bpr_add_executable(
    test_better_pull_review_agent_protocol_loop_tests
    agent_protocol_loop_tests.cpp
    "${PROJECT_SOURCE_DIR}/src/adapters/agent/src/agent_protocol_loop.cpp"
)
target_include_directories(
    test_better_pull_review_agent_protocol_loop_tests
    PRIVATE
        "${PROJECT_SOURCE_DIR}/src/adapters/agent/src"
)
target_link_libraries(
    test_better_pull_review_agent_protocol_loop_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_agent_protocol_loop_tests)
bpr_enable_warnings(test_better_pull_review_agent_protocol_loop_tests)
bpr_add_network_isolated_test(
    NAME application_agent_protocol_loop
    COMMAND test_better_pull_review_agent_protocol_loop_tests
)
set_tests_properties(
    application_agent_protocol_loop
    PROPERTIES
        PASS_REGULAR_EXPRESSION "agent-protocol-loop-tests:pass"
)

# [[BPR-2004]], RFC-BPR-0103. A turn with helpers, on the installed runtimes'
# own recorded frames.
bpr_add_executable(
    test_better_pull_review_agent_helper_turn_tests
    agent_helper_turn_tests.cpp
    "${PROJECT_SOURCE_DIR}/src/adapters/agent/src/agent_protocol_loop.cpp"
)
target_include_directories(
    test_better_pull_review_agent_helper_turn_tests
    PRIVATE
        "${PROJECT_SOURCE_DIR}/src/adapters/agent/src"
)
target_compile_definitions(
    test_better_pull_review_agent_helper_turn_tests
    PRIVATE
        "BPR_AGENT_TRACE_DIR=\"${PROJECT_SOURCE_DIR}/tests/fixtures/agent/traces\""
)
target_link_libraries(
    test_better_pull_review_agent_helper_turn_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_agent_helper_turn_tests)
bpr_enable_warnings(test_better_pull_review_agent_helper_turn_tests)
bpr_add_network_isolated_test(
    NAME application_agent_helper_turn
    COMMAND test_better_pull_review_agent_helper_turn_tests
)
set_tests_properties(
    application_agent_helper_turn
    PROPERTIES
        PASS_REGULAR_EXPRESSION "agent-helper-turn-tests:pass"
)

bpr_add_executable(
    test_better_pull_review_agent_finding_protocol_tests
    agent_finding_protocol_tests.cpp
    "${PROJECT_SOURCE_DIR}/src/adapters/agent/src/agent_protocol_loop.cpp"
)
target_include_directories(
    test_better_pull_review_agent_finding_protocol_tests
    PRIVATE
        "${PROJECT_SOURCE_DIR}/src/adapters/agent/src"
)
target_link_libraries(
    test_better_pull_review_agent_finding_protocol_tests
    PRIVATE
        BetterPullReview::Application
)
# The real child fixture only exists where Qt is configured, because that is
# where the process adapter it serves exists. Without it the suite still proves
# the wire contract and every typed cause; it reports the absence rather than
# passing quietly on a course it did not run.
if(BPR_BUILD_QT)
    target_compile_definitions(
        test_better_pull_review_agent_finding_protocol_tests
        PRIVATE
            "BPR_AGENT_CANARY_EXECUTABLE=\"$<TARGET_FILE:test_better_pull_review_agent_canary>\""
    )
    add_dependencies(
        test_better_pull_review_agent_finding_protocol_tests
        test_better_pull_review_agent_canary
    )
endif()
bpr_enable_hardening(test_better_pull_review_agent_finding_protocol_tests)
bpr_enable_warnings(test_better_pull_review_agent_finding_protocol_tests)

bpr_add_network_isolated_test(
    NAME application_agent_finding_protocol
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_agent_finding_protocol_tests
)
set_tests_properties(
    application_agent_finding_protocol
    PROPERTIES
        PASS_REGULAR_EXPRESSION "agent-finding-protocol-tests:pass"
)

bpr_add_executable(
    test_better_pull_review_agent_comment_workshop_host_tests
    agent_comment_workshop_host_tests.cpp
)
target_link_libraries(
    test_better_pull_review_agent_comment_workshop_host_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_agent_comment_workshop_host_tests)
bpr_enable_warnings(test_better_pull_review_agent_comment_workshop_host_tests)

bpr_add_network_isolated_test(
    NAME application_agent_comment_workshop_host
    COMMAND test_better_pull_review_agent_comment_workshop_host_tests
)
set_tests_properties(
    application_agent_comment_workshop_host
    PROPERTIES
        PASS_REGULAR_EXPRESSION "agent-comment-workshop-host-tests:pass"
)

bpr_add_executable(
    test_better_pull_review_agent_invocation_host_tests
    agent_invocation_host_tests.cpp
)
target_link_libraries(
    test_better_pull_review_agent_invocation_host_tests
    PRIVATE
        BetterPullReview::Application
)
if(WIN32)
    target_link_libraries(test_better_pull_review_agent_invocation_host_tests
        PRIVATE BetterPullReview::Platform Advapi32)
endif()
bpr_enable_hardening(test_better_pull_review_agent_invocation_host_tests)
bpr_enable_warnings(test_better_pull_review_agent_invocation_host_tests)

bpr_add_network_isolated_test(
    NAME application_agent_invocation_host
    COMMAND test_better_pull_review_agent_invocation_host_tests
)
set_tests_properties(
    application_agent_invocation_host
    PROPERTIES
        PASS_REGULAR_EXPRESSION "agent-invocation-host-tests:pass"
)
bpr_add_network_isolated_test(
    NAME application_agent_workspace_entry_limit
    COMMAND test_better_pull_review_agent_invocation_host_tests --large-entry-project
)
set_tests_properties(application_agent_workspace_entry_limit PROPERTIES
    PASS_REGULAR_EXPRESSION "native-large-entry-project:pass"
    RUN_SERIAL TRUE TIMEOUT 180)
endif()

bpr_add_executable(
    test_better_pull_review_notification_delivery_tests
    notification_delivery_tests.cpp
)
target_link_libraries(
    test_better_pull_review_notification_delivery_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_notification_delivery_tests)
bpr_enable_warnings(test_better_pull_review_notification_delivery_tests)

bpr_add_network_isolated_test(
    NAME application_notification_delivery
    COMMAND test_better_pull_review_notification_delivery_tests
)
set_tests_properties(
    application_notification_delivery
    PROPERTIES
        PASS_REGULAR_EXPRESSION "notification-delivery-tests:pass"
)

bpr_add_executable(
    test_better_pull_review_device_authorization_host_tests
    device_authorization_application_host_tests.cpp
)
target_link_libraries(
    test_better_pull_review_device_authorization_host_tests
    PRIVATE
        BetterPullReview::Application
)
target_compile_definitions(
    test_better_pull_review_device_authorization_host_tests
    PRIVATE BPR_APPLICATION_TESTING=1
)
bpr_enable_hardening(test_better_pull_review_device_authorization_host_tests)
bpr_enable_warnings(test_better_pull_review_device_authorization_host_tests)

bpr_add_network_isolated_test(
    NAME application_device_authorization_host
    COMMAND test_better_pull_review_device_authorization_host_tests
)
set_tests_properties(
    application_device_authorization_host
    PROPERTIES
        PASS_REGULAR_EXPRESSION "device-authorization-host-tests:pass"
)

bpr_add_executable(
    test_better_pull_review_device_authorization_refresh_tests
    device_authorization_refresh_tests.cpp
)
target_link_libraries(
    test_better_pull_review_device_authorization_refresh_tests
    PRIVATE
        BetterPullReview::Application
)
target_compile_definitions(
    test_better_pull_review_device_authorization_refresh_tests
    PRIVATE BPR_APPLICATION_TESTING=1
)
bpr_enable_hardening(test_better_pull_review_device_authorization_refresh_tests)
bpr_enable_warnings(test_better_pull_review_device_authorization_refresh_tests)

bpr_add_network_isolated_test(
    NAME application_device_authorization_refresh
    COMMAND test_better_pull_review_device_authorization_refresh_tests
)
set_tests_properties(
    application_device_authorization_refresh
    PROPERTIES
        PASS_REGULAR_EXPRESSION "device-authorization-refresh-tests:pass"
)

bpr_add_executable(
    test_better_pull_review_commit_filter_model_tests
    commit_filter_model_tests.cpp
)
target_link_libraries(
    test_better_pull_review_commit_filter_model_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_commit_filter_model_tests)
bpr_enable_warnings(test_better_pull_review_commit_filter_model_tests)

bpr_add_network_isolated_test(
    NAME application_commit_filter_model
    COMMAND test_better_pull_review_commit_filter_model_tests
)
set_tests_properties(
    application_commit_filter_model
    PROPERTIES
        PASS_REGULAR_EXPRESSION "commit-filter-model-tests:pass"
        TIMEOUT 60
)

bpr_add_executable(
    test_better_pull_review_workbench_snapshot_observation_tests
    workbench_snapshot_observation_tests.cpp
)
target_link_libraries(
    test_better_pull_review_workbench_snapshot_observation_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_workbench_snapshot_observation_tests)
bpr_enable_warnings(test_better_pull_review_workbench_snapshot_observation_tests)

bpr_add_network_isolated_test(
    NAME application_workbench_snapshot_observation
    COMMAND test_better_pull_review_workbench_snapshot_observation_tests
)
set_tests_properties(
    application_workbench_snapshot_observation
    PROPERTIES
        PASS_REGULAR_EXPRESSION "workbench-snapshot-observation-tests:pass"
        TIMEOUT 60
)

bpr_add_executable(
    test_better_pull_review_pull_request_overview_tests
    pull_request_overview_tests.cpp
)
target_link_libraries(
    test_better_pull_review_pull_request_overview_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_pull_request_overview_tests)
bpr_enable_warnings(test_better_pull_review_pull_request_overview_tests)

bpr_add_network_isolated_test(
    NAME application_pull_request_overview
    COMMAND test_better_pull_review_pull_request_overview_tests
)
set_tests_properties(
    application_pull_request_overview
    PROPERTIES
        PASS_REGULAR_EXPRESSION "pull-request-overview-tests:pass"
        TIMEOUT 60
)

if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1179]]
# The MCP context helper's evidence is what a separate process reaches, so the
# canary drives the shipped executable over real stdio rather than calling the
# library in-process. It links the adapter as well, because the advertised tool
# list is compared against the compiled enumeration and the source text.
bpr_add_executable(
    test_better_pull_review_mcp_context_helper_tests
    mcp_context_helper_tests.cpp
)
target_link_libraries(
    test_better_pull_review_mcp_context_helper_tests
    PRIVATE
        BetterPullReview::AdapterMcp
)
target_compile_definitions(
    test_better_pull_review_mcp_context_helper_tests
    PRIVATE
        "BPR_MCP_HELPER_EXECUTABLE=\"$<TARGET_FILE:tool_better_pull_review_mcp_context_helper>\""
        "BPR_MCP_TOOL_SOURCE=\"${PROJECT_SOURCE_DIR}/src/adapters/mcp/include/bpr/adapters/mcp/mcp_context_helper.hpp\""
)
add_dependencies(
    test_better_pull_review_mcp_context_helper_tests
    tool_better_pull_review_mcp_context_helper
)
bpr_enable_hardening(test_better_pull_review_mcp_context_helper_tests)
bpr_enable_warnings(test_better_pull_review_mcp_context_helper_tests)

# No LOOPBACK_PORT_COUNT: the helper declares no socket surface at all, so the
# default of zero is the claim rather than an omission.
# BPR-0522: the suite's three filesystem rows reach weakly_canonical on the
# snapshot root, and a lowbox token refuses the drive-letter translation that
# needs, so inside the AppContainer the helper answers snapshot_unavailable
# where path_outside_snapshot is expected (BPR-0362's cause, measured on the
# Windows station); outside it the whole suite passes. The helper itself
# opens no socket, so the exemption costs no network claim.
bpr_add_network_isolated_test(
    NAME application_mcp_context_helper
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_mcp_context_helper_tests
)
set_tests_properties(
    application_mcp_context_helper
    PROPERTIES
        PASS_REGULAR_EXPRESSION "mcp-context-helper-tests:pass"
        TIMEOUT 120
)

# Exercise the shipped helper with hostile environment names and full/closed
# stderr pipes. The Windows synchronous-write course is explicitly pending.
if(UNIX)
    bpr_add_network_isolated_test(
        NAME application_mcp_terminal_diagnostics
        COMMAND
            Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/audit_terminal_diagnostics.py"
            --helper "$<TARGET_FILE:tool_better_pull_review_mcp_context_helper>"
    )
    set_tests_properties(application_mcp_terminal_diagnostics PROPERTIES TIMEOUT 30)
endif()
endif()

bpr_add_executable(
    test_better_pull_review_review_submission_contract_application_tests
    review_submission_contract_tests.cpp
)
target_link_libraries(
    test_better_pull_review_review_submission_contract_application_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_review_submission_contract_application_tests)
bpr_enable_warnings(test_better_pull_review_review_submission_contract_application_tests)
bpr_add_network_isolated_test(
    NAME application_review_submission_contract
    COMMAND test_better_pull_review_review_submission_contract_application_tests
)

bpr_add_executable(test_better_pull_review_review_submission_application_host_tests
    review_submission_application_host_tests.cpp)
target_link_libraries(test_better_pull_review_review_submission_application_host_tests
    PRIVATE BetterPullReview::Application)
target_include_directories(test_better_pull_review_review_submission_application_host_tests
    PRIVATE "${PROJECT_SOURCE_DIR}/src/application/src")
target_compile_definitions(test_better_pull_review_review_submission_application_host_tests
    PRIVATE BPR_APPLICATION_TESTING=1)
bpr_enable_hardening(test_better_pull_review_review_submission_application_host_tests)
bpr_enable_warnings(test_better_pull_review_review_submission_application_host_tests)
bpr_add_network_isolated_test(NAME application_review_submission_application_host
    COMMAND test_better_pull_review_review_submission_application_host_tests)

bpr_add_executable(
    test_better_pull_review_application_setup_destination_tests
    setup_destination_tests.cpp
)
target_link_libraries(test_better_pull_review_application_setup_destination_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_application_setup_destination_tests)
bpr_enable_warnings(test_better_pull_review_application_setup_destination_tests)
bpr_add_network_isolated_test(
    NAME application_setup_destination
    COMMAND test_better_pull_review_application_setup_destination_tests
)

bpr_add_executable(test_better_pull_review_application_profile_registry_tests profile_registry_tests.cpp)
target_link_libraries(test_better_pull_review_application_profile_registry_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_application_profile_registry_tests)
bpr_enable_warnings(test_better_pull_review_application_profile_registry_tests)
bpr_add_network_isolated_test(NAME application_profile_registry COMMAND test_better_pull_review_application_profile_registry_tests)
set_tests_properties(application_profile_registry PROPERTIES TIMEOUT 60)

bpr_add_executable(test_better_pull_review_application_profile_storage_authority_tests profile_storage_authority_tests.cpp)
target_link_libraries(test_better_pull_review_application_profile_storage_authority_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_application_profile_storage_authority_tests)
bpr_enable_warnings(test_better_pull_review_application_profile_storage_authority_tests)
bpr_add_network_isolated_test(NAME application_profile_storage_authority COMMAND test_better_pull_review_application_profile_storage_authority_tests)
set_tests_properties(application_profile_storage_authority PROPERTIES TIMEOUT 60)

bpr_add_executable(test_better_pull_review_application_profile_startup_admission_tests profile_startup_admission_tests.cpp)
target_link_libraries(test_better_pull_review_application_profile_startup_admission_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_application_profile_startup_admission_tests)
bpr_enable_warnings(test_better_pull_review_application_profile_startup_admission_tests)
bpr_add_network_isolated_test(NAME application_profile_startup_admission COMMAND test_better_pull_review_application_profile_startup_admission_tests)
set_tests_properties(application_profile_startup_admission PROPERTIES TIMEOUT 60)

bpr_add_executable(test_better_pull_review_application_profile_management_host_tests profile_management_host_tests.cpp)
target_link_libraries(test_better_pull_review_application_profile_management_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_application_profile_management_host_tests)
bpr_enable_warnings(test_better_pull_review_application_profile_management_host_tests)
bpr_add_network_isolated_test(NAME application_profile_management_host COMMAND test_better_pull_review_application_profile_management_host_tests)
set_tests_properties(application_profile_management_host PROPERTIES TIMEOUT 60)

bpr_add_executable(test_better_pull_review_application_github_window_read_host_tests github_window_read_host_tests.cpp)
target_link_libraries(test_better_pull_review_application_github_window_read_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_application_github_window_read_host_tests)
bpr_enable_warnings(test_better_pull_review_application_github_window_read_host_tests)
bpr_add_network_isolated_test(NAME application_github_window_read_host COMMAND test_better_pull_review_application_github_window_read_host_tests)

bpr_add_executable(test_better_pull_review_application_appearance_profile_consumers_tests appearance_profile_consumers_tests.cpp)
target_link_libraries(test_better_pull_review_application_appearance_profile_consumers_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_application_appearance_profile_consumers_tests)
bpr_enable_warnings(test_better_pull_review_application_appearance_profile_consumers_tests)
bpr_add_network_isolated_test(NAME application_appearance_profile_consumers COMMAND test_better_pull_review_application_appearance_profile_consumers_tests)

bpr_add_executable(test_better_pull_review_application_workbench_preferences_consumers_tests workbench_preferences_consumers_tests.cpp)
target_link_libraries(test_better_pull_review_application_workbench_preferences_consumers_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_application_workbench_preferences_consumers_tests)
bpr_enable_warnings(test_better_pull_review_application_workbench_preferences_consumers_tests)
bpr_add_network_isolated_test(NAME application_workbench_preferences_consumers COMMAND test_better_pull_review_application_workbench_preferences_consumers_tests)

bpr_add_executable(test_better_pull_review_shared_draft_application_host_tests shared_draft_application_host_tests.cpp)
target_link_libraries(test_better_pull_review_shared_draft_application_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_shared_draft_application_host_tests)
bpr_enable_warnings(test_better_pull_review_shared_draft_application_host_tests)
bpr_add_network_isolated_test(NAME application_shared_draft_application_host COMMAND test_better_pull_review_shared_draft_application_host_tests)

bpr_add_executable(test_better_pull_review_window_review_restoration_host_tests window_review_restoration_host_tests.cpp)
target_link_libraries(test_better_pull_review_window_review_restoration_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_window_review_restoration_host_tests)
bpr_enable_warnings(test_better_pull_review_window_review_restoration_host_tests)
bpr_add_network_isolated_test(NAME application_window_review_restoration COMMAND test_better_pull_review_window_review_restoration_host_tests)
set_tests_properties(application_window_review_restoration PROPERTIES TIMEOUT 60)

bpr_add_executable(test_better_pull_review_document_tab_host_tests document_tab_host_tests.cpp)
target_link_libraries(test_better_pull_review_document_tab_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_document_tab_host_tests)
bpr_enable_warnings(test_better_pull_review_document_tab_host_tests)
bpr_add_network_isolated_test(NAME application_document_tab_host COMMAND test_better_pull_review_document_tab_host_tests)
set_tests_properties(application_document_tab_host PROPERTIES TIMEOUT 60)

bpr_add_executable(test_source_search_host source_search_host_tests.cpp)
target_link_libraries(test_source_search_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_source_search_host)
bpr_enable_warnings(test_source_search_host)
bpr_add_network_isolated_test(NAME application_source_search_host COMMAND test_source_search_host)

bpr_add_executable(test_release_maintenance_host release_maintenance_host_tests.cpp)
target_link_libraries(test_release_maintenance_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_release_maintenance_host)
bpr_enable_warnings(test_release_maintenance_host)
bpr_add_network_isolated_test(NAME application_release_maintenance COMMAND test_release_maintenance_host)
set_tests_properties(application_release_maintenance PROPERTIES TIMEOUT 30)

# [[BPR-1828]]. Review mutation and agent workspace diagnostics records.
bpr_add_executable(test_operation_diagnostics operation_diagnostics_tests.cpp)
target_link_libraries(test_operation_diagnostics PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_operation_diagnostics)
bpr_enable_warnings(test_operation_diagnostics)
bpr_add_network_isolated_test(NAME application_operation_diagnostics COMMAND test_operation_diagnostics)
set_tests_properties(application_operation_diagnostics PROPERTIES PASS_REGULAR_EXPRESSION "operation-diagnostics-tests:pass" TIMEOUT 30)

# [[BPR-1831]]. Clone scan, image and avatar fetch and notification diagnostics records.
bpr_add_executable(test_host_operation_diagnostics host_operation_diagnostics_tests.cpp)
target_link_libraries(test_host_operation_diagnostics PRIVATE BetterPullReview::Application)
# The clone scan's host is an agent integration; an agent-free graph checks the rest.
if(BPR_BUILD_AGENT_INTEGRATIONS)
    target_compile_definitions(test_host_operation_diagnostics PRIVATE BPR_TEST_CLONE_LINK_HOST=1)
endif()
bpr_enable_hardening(test_host_operation_diagnostics)
bpr_enable_warnings(test_host_operation_diagnostics)
bpr_add_network_isolated_test(NAME application_host_operation_diagnostics COMMAND test_host_operation_diagnostics)
set_tests_properties(application_host_operation_diagnostics PROPERTIES PASS_REGULAR_EXPRESSION "host-operation-diagnostics-tests:pass" TIMEOUT 30)

# [[BPR-1830]]. MCP helper, tour import and typed tour and round failure records.
bpr_add_executable(test_helper_tour_round_diagnostics helper_tour_round_diagnostics_tests.cpp)
target_link_libraries(test_helper_tour_round_diagnostics PRIVATE BetterPullReview::Application)
if(BPR_BUILD_AGENT_INTEGRATIONS)
    target_compile_definitions(test_helper_tour_round_diagnostics PRIVATE BPR_TEST_MCP_SUPERVISOR=1)
endif()
bpr_enable_hardening(test_helper_tour_round_diagnostics)
bpr_enable_warnings(test_helper_tour_round_diagnostics)
bpr_add_network_isolated_test(NAME application_helper_tour_round_diagnostics COMMAND test_helper_tour_round_diagnostics)
set_tests_properties(application_helper_tour_round_diagnostics PROPERTIES PASS_REGULAR_EXPRESSION "helper-tour-round-diagnostics-tests:pass" TIMEOUT 30)

if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1179]]
bpr_add_executable(test_better_pull_review_agent_chat_reply_tests agent_chat_reply_tests.cpp)
target_link_libraries(test_better_pull_review_agent_chat_reply_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_agent_chat_reply_tests)
bpr_enable_warnings(test_better_pull_review_agent_chat_reply_tests)
bpr_add_network_isolated_test(NAME application_agent_chat_replies COMMAND test_better_pull_review_agent_chat_reply_tests)
set_tests_properties(application_agent_chat_replies PROPERTIES PASS_REGULAR_EXPRESSION "agent-chat-reply-tests:pass" TIMEOUT 30)
endif()

if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1301]]
bpr_add_executable(test_better_pull_review_claude_process_wrapper_host_tests claude_process_wrapper_tests.cpp)
target_link_libraries(test_better_pull_review_claude_process_wrapper_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_claude_process_wrapper_host_tests)
bpr_enable_warnings(test_better_pull_review_claude_process_wrapper_host_tests)
bpr_add_network_isolated_test(NAME application_claude_process_wrapper COMMAND test_better_pull_review_claude_process_wrapper_host_tests)
set_tests_properties(application_claude_process_wrapper PROPERTIES PASS_REGULAR_EXPRESSION "claude-process-wrapper-host-tests:pass" TIMEOUT 30)
# [[BPR-1748]]. RFC-BPR-0092 Q5: Codex and the plain-text harness get
# an absolute program.
bpr_add_executable(test_better_pull_review_agent_program_resolution_host_tests agent_program_resolution_tests.cpp)
target_link_libraries(test_better_pull_review_agent_program_resolution_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_agent_program_resolution_host_tests)
bpr_enable_warnings(test_better_pull_review_agent_program_resolution_host_tests)
bpr_add_network_isolated_test(NAME application_agent_program_resolution COMMAND test_better_pull_review_agent_program_resolution_host_tests)
set_tests_properties(application_agent_program_resolution PROPERTIES PASS_REGULAR_EXPRESSION "agent-program-resolution-tests:pass" TIMEOUT 30)
# [[BPR-1749]]. RFC-BPR-0092 M2: detection, the status check, the choice.
bpr_add_executable(test_better_pull_review_agent_setup_host_tests agent_setup_host_tests.cpp)
target_link_libraries(test_better_pull_review_agent_setup_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_agent_setup_host_tests)
bpr_enable_warnings(test_better_pull_review_agent_setup_host_tests)
bpr_add_network_isolated_test(NAME application_agent_setup_host COMMAND test_better_pull_review_agent_setup_host_tests)
set_tests_properties(application_agent_setup_host PROPERTIES PASS_REGULAR_EXPRESSION "agent-setup-host-tests:pass" TIMEOUT 30)

# [[BPR-1750]]. RFC-BPR-0092 M3: clone folders, discovery and links.
bpr_add_executable(test_better_pull_review_clone_link_host_tests clone_link_host_tests.cpp)
target_link_libraries(test_better_pull_review_clone_link_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_clone_link_host_tests)
bpr_enable_warnings(test_better_pull_review_clone_link_host_tests)
bpr_add_network_isolated_test(NAME application_clone_link_host COMMAND test_better_pull_review_clone_link_host_tests)
set_tests_properties(application_clone_link_host PROPERTIES PASS_REGULAR_EXPRESSION "clone-link-host-tests:pass" TIMEOUT 30)
# [[BPR-1752]]. RFC-BPR-0092 D1: the review skill's copy, offers and the brief's skill.
bpr_add_executable(test_better_pull_review_review_skill_host_tests review_skill_host_tests.cpp)
target_link_libraries(test_better_pull_review_review_skill_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_review_skill_host_tests)
bpr_enable_warnings(test_better_pull_review_review_skill_host_tests)
bpr_add_network_isolated_test(NAME application_review_skill_host COMMAND test_better_pull_review_review_skill_host_tests)
set_tests_properties(application_review_skill_host PROPERTIES PASS_REGULAR_EXPRESSION "review-skill-host-tests:pass" TIMEOUT 30)
# [[BPR-1753]]. Owner decision (b): one conversation per pull request.
bpr_add_executable(test_better_pull_review_agent_conversation_host_tests agent_conversation_host_tests.cpp)
target_link_libraries(test_better_pull_review_agent_conversation_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_agent_conversation_host_tests)
bpr_enable_warnings(test_better_pull_review_agent_conversation_host_tests)
bpr_add_network_isolated_test(NAME application_agent_conversation_host COMMAND test_better_pull_review_agent_conversation_host_tests)
# RFC-BPR-0126 AC04 ([[BPR-2151]]). One session's queue across windows.
bpr_add_executable(test_better_pull_review_agent_queue_host_tests agent_queue_host_tests.cpp)
target_link_libraries(test_better_pull_review_agent_queue_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_agent_queue_host_tests)
bpr_enable_warnings(test_better_pull_review_agent_queue_host_tests)
bpr_add_network_isolated_test(NAME application_agent_queue_host COMMAND test_better_pull_review_agent_queue_host_tests)
# RFC-BPR-0126 AC06 ([[BPR-2152]]): durable handoff and crash recovery.
bpr_add_executable(test_better_pull_review_agent_queue_handoff_tests agent_queue_handoff_tests.cpp)
target_link_libraries(test_better_pull_review_agent_queue_handoff_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_agent_queue_handoff_tests)
bpr_enable_warnings(test_better_pull_review_agent_queue_handoff_tests)
bpr_add_network_isolated_test(NAME application_agent_queue_handoff COMMAND test_better_pull_review_agent_queue_handoff_tests)
bpr_add_executable(test_better_pull_review_review_agent_runtime_tests review_agent_runtime_tests.cpp)
target_link_libraries(test_better_pull_review_review_agent_runtime_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_review_agent_runtime_tests)
bpr_enable_warnings(test_better_pull_review_review_agent_runtime_tests)
bpr_add_network_isolated_test(NAME application_review_agent_runtime COMMAND test_better_pull_review_review_agent_runtime_tests)
set_tests_properties(application_agent_conversation_host PROPERTIES PASS_REGULAR_EXPRESSION "agent-conversation-host-tests:pass" TIMEOUT 30)
# [[BPR-2185]] (review N1 of BPR-2179). The suggested prompts' host: a save
# is written from the revision it names; stale and failed change nothing.
bpr_add_executable(test_better_pull_review_prompt_macro_host_tests prompt_macro_host_tests.cpp)
target_link_libraries(test_better_pull_review_prompt_macro_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_prompt_macro_host_tests)
bpr_enable_warnings(test_better_pull_review_prompt_macro_host_tests)
bpr_add_network_isolated_test(NAME application_prompt_macro_host COMMAND test_better_pull_review_prompt_macro_host_tests)
set_tests_properties(application_prompt_macro_host PROPERTIES PASS_REGULAR_EXPRESSION "prompt-macro-host-tests:pass" TIMEOUT 30)
endif()
# RFC-BPR-0032 amendment r1. The in-window account setup host with stubbed gh.
bpr_add_executable(test_better_pull_review_account_setup_host_tests account_setup_host_tests.cpp)
target_link_libraries(test_better_pull_review_account_setup_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_account_setup_host_tests)
bpr_enable_warnings(test_better_pull_review_account_setup_host_tests)
bpr_add_network_isolated_test(NAME application_account_setup_host COMMAND test_better_pull_review_account_setup_host_tests)
set_tests_properties(application_account_setup_host PROPERTIES PASS_REGULAR_EXPRESSION "account-setup-host-tests:pass" TIMEOUT 30)

bpr_add_executable(test_review_tour_host review_tour_host_tests.cpp)
target_link_libraries(test_review_tour_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_review_tour_host)
bpr_enable_warnings(test_review_tour_host)
bpr_add_network_isolated_test(NAME application_review_tour_host COMMAND test_review_tour_host)

bpr_add_executable(test_review_publication_capability_cache review_publication_capability_cache_tests.cpp)
target_link_libraries(test_review_publication_capability_cache PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_review_publication_capability_cache)
bpr_enable_warnings(test_review_publication_capability_cache)
bpr_add_network_isolated_test(NAME application_review_publication_capability_cache COMMAND test_review_publication_capability_cache)

# [[BPR-2651]]. The server cards' learned off-hunk facts are opened and read on
# a storage lane and presented on the decision lane; the asking turn touches
# no storage.
bpr_add_executable(test_off_hunk_server_fact_host off_hunk_server_fact_host_tests.cpp)
target_link_libraries(test_off_hunk_server_fact_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_off_hunk_server_fact_host)
bpr_enable_warnings(test_off_hunk_server_fact_host)
bpr_add_network_isolated_test(NAME application_off_hunk_server_fact_host COMMAND test_off_hunk_server_fact_host)
set_tests_properties(application_off_hunk_server_fact_host PROPERTIES PASS_REGULAR_EXPRESSION "off-hunk-server-fact-host-tests:pass")

if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1179]]
# [[BPR-2281]]. Draft with agent's host.
bpr_add_executable(test_description_draft_host description_draft_host_tests.cpp)
target_link_libraries(test_description_draft_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_description_draft_host)
bpr_enable_warnings(test_description_draft_host)
bpr_add_network_isolated_test(NAME application_description_draft_host COMMAND test_description_draft_host)
set_tests_properties(application_description_draft_host PROPERTIES PASS_REGULAR_EXPRESSION "description-draft-host-tests:pass")
# [[BPR-2286]]. Ask follow-up's host.
bpr_add_executable(test_follow_up_host follow_up_host_tests.cpp)
target_link_libraries(test_follow_up_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_follow_up_host)
bpr_enable_warnings(test_follow_up_host)
bpr_add_network_isolated_test(NAME application_follow_up_host COMMAND test_follow_up_host)
set_tests_properties(application_follow_up_host PROPERTIES PASS_REGULAR_EXPRESSION "follow-up-host-tests:pass")
bpr_add_executable(test_writing_delivery writing_delivery_tests.cpp)
target_link_libraries(test_writing_delivery PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_writing_delivery)
bpr_enable_warnings(test_writing_delivery)
bpr_add_network_isolated_test(NAME application_writing_delivery COMMAND test_writing_delivery)

endif()
# [[BPR-1087]]. Accepted label buckets per pull request, file and folder from the
# accepted read model, with the kept annotations and the bounded re-tally.
bpr_add_executable(test_better_pull_review_feedback_counters_tests feedback_counters_tests.cpp)
target_link_libraries(test_better_pull_review_feedback_counters_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_feedback_counters_tests)
bpr_enable_warnings(test_better_pull_review_feedback_counters_tests)
bpr_add_network_isolated_test(NAME application_feedback_counters COMMAND test_better_pull_review_feedback_counters_tests)
set_tests_properties(application_feedback_counters PROPERTIES TIMEOUT 120 PASS_REGULAR_EXPRESSION "feedback-counters-tests:pass")
# [[BPR-1089]]. The Overview's label chips from the kept buckets: every row's
# numbers, the exact drill-down, the numeric sort and qualified unknown counts.
bpr_add_executable(test_better_pull_review_overview_feedback_tests overview_feedback_tests.cpp)
target_link_libraries(test_better_pull_review_overview_feedback_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_overview_feedback_tests)
bpr_enable_warnings(test_better_pull_review_overview_feedback_tests)
bpr_add_network_isolated_test(NAME application_overview_feedback COMMAND test_better_pull_review_overview_feedback_tests)
set_tests_properties(application_overview_feedback PROPERTIES TIMEOUT 120 PASS_REGULAR_EXPRESSION "overview-feedback-tests:pass")

# [[BPR-1094]]. What the label counters cost on 1,000 and 10,000 synthetic
# conversations, with no chips, three and all twelve: work, allocations and
# time are reported; only structural facts are asserted. Serial, so its times
# are not shared with another row.
bpr_add_executable(test_better_pull_review_feedback_counter_costs feedback_counter_cost_tests.cpp)
target_link_libraries(test_better_pull_review_feedback_counter_costs PRIVATE BetterPullReview::Application)
target_compile_definitions(test_better_pull_review_feedback_counter_costs PRIVATE "BPR_BENCH_BUILD_CONFIGURATION=\"$<CONFIG>\"")
bpr_enable_hardening(test_better_pull_review_feedback_counter_costs)
bpr_enable_warnings(test_better_pull_review_feedback_counter_costs)
bpr_add_network_isolated_test(NAME application_feedback_counter_costs COMMAND test_better_pull_review_feedback_counter_costs)
set_tests_properties(application_feedback_counter_costs PROPERTIES RUN_SERIAL TRUE TIMEOUT 300 PASS_REGULAR_EXPRESSION "feedback-counter-costs:measured")
# [[BPR-1447]]. The body digest port: every backend equals the core's SHA-256,
# and supplied digests count exactly as core-hashed ones with no body hashed on
# the window thread. The platform backend lives in the GitHub adapter, which a
# core-only tree does not build; there only the core backend is checked.
bpr_add_executable(test_better_pull_review_body_digest_port body_digest_port_tests.cpp)
target_link_libraries(test_better_pull_review_body_digest_port PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_body_digest_port)
bpr_enable_warnings(test_better_pull_review_body_digest_port)
bpr_add_network_isolated_test(NAME application_body_digest_port COMMAND test_better_pull_review_body_digest_port)
set_tests_properties(application_body_digest_port PROPERTIES TIMEOUT 120 PASS_REGULAR_EXPRESSION "body-digest-port-tests:pass")
if(BPR_BUILD_QT OR BPR_BUILD_TOUR_CLI)
    foreach(bpr_body_digest_target IN ITEMS test_better_pull_review_body_digest_port test_better_pull_review_feedback_counter_costs)
        target_link_libraries(${bpr_body_digest_target} PRIVATE BetterPullReview::AdapterGitHub)
        target_compile_definitions(${bpr_body_digest_target} PRIVATE BPR_HAS_PLATFORM_BODY_DIGEST=1)
        target_include_directories(${bpr_body_digest_target} PRIVATE "${PROJECT_SOURCE_DIR}/src/adapters/github/src")
    endforeach()
endif()

bpr_add_executable(test_better_pull_review_application_home_open_host_tests home_open_host_tests.cpp)
target_link_libraries(test_better_pull_review_application_home_open_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_application_home_open_host_tests)
bpr_enable_warnings(test_better_pull_review_application_home_open_host_tests)
bpr_add_network_isolated_test(NAME application_home_open_host COMMAND test_better_pull_review_application_home_open_host_tests)

bpr_add_executable(test_remembered_connection_host remembered_connection_host_tests.cpp)
target_link_libraries(test_remembered_connection_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_remembered_connection_host)
bpr_enable_warnings(test_remembered_connection_host)
bpr_add_network_isolated_test(NAME application_remembered_connection_host COMMAND test_remembered_connection_host)

bpr_add_executable(test_source_pr_search source_pr_search_tests.cpp)
target_link_libraries(test_source_pr_search PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_source_pr_search)
bpr_enable_warnings(test_source_pr_search)
bpr_add_network_isolated_test(NAME application_source_pr_search COMMAND test_source_pr_search)

bpr_add_executable(test_better_pull_review_application_markdown_image_host_tests markdown_image_host_tests.cpp)
target_link_libraries(test_better_pull_review_application_markdown_image_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_application_markdown_image_host_tests)
bpr_enable_warnings(test_better_pull_review_application_markdown_image_host_tests)
bpr_add_network_isolated_test(NAME application_markdown_image_host COMMAND test_better_pull_review_application_markdown_image_host_tests)

# [[BPR-1802]]. The Markdown reader's permalink snippet host.
bpr_add_executable(test_better_pull_review_application_markdown_blob_snippet_host_tests markdown_blob_snippet_host_tests.cpp)
target_link_libraries(test_better_pull_review_application_markdown_blob_snippet_host_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_application_markdown_blob_snippet_host_tests)
bpr_enable_warnings(test_better_pull_review_application_markdown_blob_snippet_host_tests)
bpr_add_network_isolated_test(NAME application_markdown_blob_snippet_host COMMAND test_better_pull_review_application_markdown_blob_snippet_host_tests)

# [[BPR-1562]]. The Markdown reader's code classification host.
bpr_add_executable(
    test_better_pull_review_application_markdown_code_syntax_host_tests
    markdown_code_syntax_host_tests.cpp
)
target_link_libraries(
    test_better_pull_review_application_markdown_code_syntax_host_tests
    PRIVATE
        BetterPullReview::Application
)
bpr_enable_hardening(test_better_pull_review_application_markdown_code_syntax_host_tests)
bpr_enable_warnings(test_better_pull_review_application_markdown_code_syntax_host_tests)

bpr_add_network_isolated_test(
    NAME application_markdown_code_syntax_host
    COMMAND test_better_pull_review_application_markdown_code_syntax_host_tests
)

bpr_add_executable(test_insights_host insights_host_tests.cpp)
target_link_libraries(test_insights_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_insights_host)
bpr_enable_warnings(test_insights_host)
bpr_add_network_isolated_test(NAME application_insights_host COMMAND test_insights_host)
set_tests_properties(application_insights_host PROPERTIES ENVIRONMENT "TZ=PST8PDT")

if(TARGET BetterPullReview::ProcessSupport)
    bpr_add_executable(test_insights_native_metrics insights_native_metrics_tests.cpp)
    target_link_libraries(test_insights_native_metrics PRIVATE BetterPullReview::ProcessSupport)
    bpr_enable_hardening(test_insights_native_metrics)
    bpr_enable_warnings(test_insights_native_metrics)
    bpr_add_network_isolated_test(NAME application_insights_native_metrics COMMAND test_insights_native_metrics)
endif()

# [[BPR-1844]]. The profile's remembered Discuss, Threads and Review Comments filters.
bpr_add_executable(test_view_filter_memory_host view_filter_memory_host_tests.cpp)
target_link_libraries(test_view_filter_memory_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_view_filter_memory_host)
bpr_enable_warnings(test_view_filter_memory_host)
bpr_add_network_isolated_test(NAME application_view_filter_memory_host COMMAND test_view_filter_memory_host)

# [[BPR-2171]]. The profile's Discuss preferences: bot marks and the column.
bpr_add_executable(test_discuss_preferences_host discuss_preferences_host_tests.cpp)
target_link_libraries(test_discuss_preferences_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_discuss_preferences_host)
bpr_enable_warnings(test_discuss_preferences_host)
bpr_add_network_isolated_test(NAME application_discuss_preferences_host COMMAND test_discuss_preferences_host)
set_tests_properties(application_discuss_preferences_host PROPERTIES PASS_REGULAR_EXPRESSION "DISCUSS_PREFERENCES_HOST_OK")

# [[BPR-1850]]. Activity notifications' poll host over a fixture transport.
bpr_add_executable(test_pull_request_activity_host pull_request_activity_host_tests.cpp)
target_link_libraries(test_pull_request_activity_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_pull_request_activity_host)
bpr_enable_warnings(test_pull_request_activity_host)
bpr_add_network_isolated_test(NAME application_pull_request_activity_host COMMAND test_pull_request_activity_host)

bpr_add_executable(test_babysitting_host babysitting_host_tests.cpp)
target_link_libraries(test_babysitting_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_babysitting_host)
bpr_enable_warnings(test_babysitting_host)
bpr_add_network_isolated_test(NAME application_babysitting_host COMMAND test_babysitting_host)

# RFC-BPR-0141 ([[BPR-2561]]). Preparation runs: admission, the budget, the
# time limit, cancellation and an answer that causes nothing.
bpr_add_executable(test_babysitting_preparation_host babysitting_preparation_host_tests.cpp)
target_link_libraries(test_babysitting_preparation_host PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_babysitting_preparation_host)
bpr_enable_warnings(test_babysitting_preparation_host)
bpr_add_network_isolated_test(NAME application_babysitting_preparation_host COMMAND test_babysitting_preparation_host)
set_tests_properties(application_babysitting_preparation_host PROPERTIES PASS_REGULAR_EXPRESSION "babysitting-preparation-host:pass")

# [[BPR-1914]], [[BPR-1915]]. A turn of the tour conversation: the request
# replays the earlier turns with the passage and the question and carries the
# style section, and the answer is read strictly.
bpr_add_executable(test_better_pull_review_tour_agent_conversation_tests tour_agent_conversation_tests.cpp)
target_link_libraries(test_better_pull_review_tour_agent_conversation_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_tour_agent_conversation_tests)
bpr_enable_warnings(test_better_pull_review_tour_agent_conversation_tests)
bpr_add_network_isolated_test(NAME application_tour_agent_conversation COMMAND test_better_pull_review_tour_agent_conversation_tests)
set_tests_properties(application_tour_agent_conversation PROPERTIES PASS_REGULAR_EXPRESSION "tour-agent-conversation:pass")

if(BPR_BUILD_AGENT_INTEGRATIONS)
# [[BPR-2007]], RFC-BPR-0104 AC03. The scratch folder's lifetime and bound.
bpr_add_executable(test_better_pull_review_agent_scratch_folder_tests agent_scratch_folder_tests.cpp)
target_link_libraries(test_better_pull_review_agent_scratch_folder_tests PRIVATE BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_agent_scratch_folder_tests)
bpr_enable_warnings(test_better_pull_review_agent_scratch_folder_tests)
bpr_add_network_isolated_test(NAME application_agent_scratch_folder COMMAND test_better_pull_review_agent_scratch_folder_tests)
set_tests_properties(application_agent_scratch_folder PROPERTIES PASS_REGULAR_EXPRESSION "agent-scratch-folder-tests:pass")
endif()
