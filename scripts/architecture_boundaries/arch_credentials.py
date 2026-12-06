"""Architecture gate, part 6: native HTTPS and the platform credential
stores (``VerifyArchitectureBoundaries.cmake`` lines 4986-5826)."""

from __future__ import annotations

from collections.abc import Iterator

from .arch_common import (
    GITHUB_CLI_TRANSPORT,
    GITHUB_NATIVE_HTTPS,
    GITHUB_NATIVE_HTTPS_INTERFACE,
    GITHUB_WIRE_VALIDATION,
    GITHUB_WIRE_VALIDATION_INTERFACE,
    LINUX_SECRET_SERVICE,
    MACOS_KEYCHAIN,
    WINDOWS_CREDENTIAL_MANAGER,
    Gate,
    cmake_list,
    compact,
    count,
    find,
    rule,
    say,
    substring,
)
from .arch_github_process import cli_transport

EFFECT_EXECUTOR = "(^|[^A-Za-z0-9_])application::effect_executor([^A-Za-z0-9_]|$)"


def rejected(g: Gate, contents: str, relative: str, checks: tuple[tuple[str, str], ...], kind: str = "") -> Iterator[str]:
    """A ``reject_<file>_surface(pattern surface)`` sequence."""
    for pattern, surface in checks:
        if g.m(contents, pattern):
            yield say(f"Forbidden {kind}{surface} surface in ", f"{relative}: {pattern}")


def native_sources(g: Gate) -> tuple[str, str, str]:
    """The native HTTPS, wire validation and CLI transport texts, read after
    the two interface headers as the script read them."""
    cli_transport(g)
    g.read(GITHUB_NATIVE_HTTPS_INTERFACE)
    g.read(GITHUB_WIRE_VALIDATION_INTERFACE)
    return g.read(GITHUB_NATIVE_HTTPS), g.read(GITHUB_WIRE_VALIDATION), g.read(GITHUB_CLI_TRANSPORT)


@rule("arch.native-https-standard-headers")
def native_https_standard_headers(g: Gate) -> Iterator[str]:
    cli_transport(g)
    for header in (GITHUB_NATIVE_HTTPS_INTERFACE, GITHUB_WIRE_VALIDATION_INTERFACE):
        contents = g.read(header)
        for pattern in (
            "#[ \t]*include[ \t]*[<\"]Q",
            "#[ \t]*include[ \t]*[<\"]Qt",
            "(^|[^A-Za-z0-9_])Q[A-Z][A-Za-z0-9_]*",
            "#[ \t]*include[ \t]*[<\"](windows\\.h|winhttp\\.h|Security/|SystemConfiguration/|sys/socket\\.h|curl/)",
            "(^|[^A-Za-z0-9_])(HANDLE|SOCKET|CF[A-Z][A-Za-z0-9_]*|CURL[A-Za-z0-9_]*)([^A-Za-z0-9_]|$)",
        ):
            if g.m(contents, pattern):
                yield say(
                    "GitHub native HTTPS interfaces must remain standard C++ ",
                    f"and effect-free in {header}: ",
                    pattern,
                )


NATIVE_HTTPS_PATTERNS = (
    "#[ \t]*include[ \t]*[<\"]QNetworkAccessManager[>\"]",
    "#[ \t]*include[ \t]*[<\"]QSslConfiguration[>\"]",
    "QNetworkProxyFactory::systemProxyForQuery[ \t\r\n]*\\(",
    "maximum_system_proxy_candidates",
    "proxy_candidate_retryable[ \t\r\n]*\\(",
    "QNetworkRequest::ManualRedirectPolicy",
    "QSslSocket::VerifyPeer",
    "QSsl::TlsV1_2OrLater",
    "QSslConfiguration::systemCaCertificates[ \t\r\n]*\\(",
    "setLocalCertificateChain[ \t\r\n]*\\([ \t\r\n]*\\{[ \t\r\n]*\\}[ \t\r\n]*\\)",
    "setBackendConfiguration[ \t\r\n]*\\([ \t\r\n]*\\{[ \t\r\n]*\\}[ \t\r\n]*\\)",
    "QNetworkAccessManager::sslErrors",
    "QNetworkReply::encrypted",
    "QNetworkRequest::Http2AllowedAttribute",
    "\"Accept-Encoding\"",
    "\"identity\"",
    "\"Accept-Language\"",
    "std::stop_callback",
    "active_hop_guard",
    "remaining_before_deadline[ \t\r\n]*\\(",
    "Done\\.notify_one[ \t\r\n]*\\(",
    "setTransferTimeout[ \t\r\n]*\\(",
    "setReadBufferSize[ \t\r\n]*\\(",
    "validate_github_redirect_target[ \t\r\n]*\\(",
    "validate_github_wire_request[ \t\r\n]*\\(",
    "BPR_NATIVE_HTTPS_TESTING",
    "QSslSocket::activeBackend[ \t\r\n]*\\(",
)

NATIVE_HTTPS_SURFACES = (
    ("(ignoreSslErrors|QSslSocket::VerifyNone|setPeerVerifyName[ \t\r\n]*\\()", "certificate bypass"),
    ("(QSslConfiguration::setDefaultConfiguration|QSslSocket::setActiveBackend)", "process-global TLS mutation"),
    (
        "(QNetworkProxy::setApplicationProxy|QNetworkProxyFactory::setUseSystemConfiguration|QNetworkProxyFactory::setApplicationProxyFactory)",
        "global proxy mutation",
    ),
    (
        "(QNetworkRequest::(NoLessSafeRedirectPolicy|SameOriginRedirectPolicy|UserVerifiedRedirectPolicy)|FollowRedirectsAttribute)",
        "automatic redirect",
    ),
    ("\\.[ \t\r\n]*read(All|Line)[ \t\r\n]*\\(", "unbounded response read"),
    (
        "(errorString|reasonPhrase|std::(cout|cerr|clog)|(^|[^A-Za-z0-9_])(printf|fprintf|puts|fputs|perror|syslog|os_log|NSLog|qDebug|qInfo|qWarning|qCritical|qFatal)[ \t\r\n]*\\(|spdlog)",
        "raw diagnostic or logging",
    ),
    (
        "(QNetworkDiskCache|setCookieJar[ \t\r\n]*\\(|QSettings|QFile|QProcess|QTcp(Server|Socket)|QUdpSocket|QLocalServer)",
        "persistence, process, listener, or raw socket",
    ),
    (
        "(qgetenv[ \t\r\n]*\\(|qEnvironmentVariable[A-Za-z0-9_]*[ \t\r\n]*\\(|(^|[^A-Za-z0-9_])(getenv|secure_getenv|_wgetenv|environ)([^A-Za-z0-9_]|$))",
        "ambient environment",
    ),
)


@rule("arch.native-https")
def native_https(g: Gate) -> Iterator[str]:
    https, validation, transport = native_sources(g)
    for pattern in NATIVE_HTTPS_PATTERNS:
        if not g.m(https, pattern):
            yield say(
                "GitHub native HTTPS must retain explicit system proxy/trust, ",
                "manual redirect, cancellation, protocol, and resource policy: ",
                pattern,
            )
    for consumer in (https, transport):
        if not g.m(consumer, "#[ \t]*include[ \t]*[<\"]github_wire_request_validation\\.hpp[>\"]"):
            yield say(
                "GitHub transports must use the shared correlation and outbound ",
                "request validator",
            )
    if not g.m(validation, "validate_outbound_read_request[ \t\r\n]*\\("):
        yield say(
            "Shared GitHub wire validation must recompile and validate the ",
            "canonical read-only request",
        )
    yield from rejected(g, https, GITHUB_NATIVE_HTTPS, NATIVE_HTTPS_SURFACES, "native HTTPS ")


def keychain(g: Gate) -> str:
    native_sources(g)
    return g.read(MACOS_KEYCHAIN)


MACOS_KEYCHAIN_SURFACES = (
    (
        "kSec(UseDataProtectionKeychain|AttrSynchronizable|AttrAccessGroup|AttrAccessible[A-Za-z0-9_]*)",
        "Keychain backend-switch",
    ),
    ("(application::decision_executor|DecisionLane|decision_lane)", "serialized decision-executor"),
    (
        "kSec(Class(InternetPassword|Certificate|Key|Identity)|Return(Attributes|Ref|PersistentRef)|MatchLimitAll|UseAuthenticationUI(Allow|Skip))",
        "Keychain query-policy",
    ),
    (
        "(SecCopyErrorMessageString|#[ \t]*include[ \t]*<format>|std::(format|vformat|to_string)|([io]stringstream|snprintf|sprintf)[ \t\r\n]*\\(|QString::number)",
        "raw operating-system error formatting",
    ),
    (
        "(#[ \t]*include[ \t]*[<\"](Q|Qt|AppKit/|UIKit/)|(^|[^A-Za-z0-9_])(Q[A-Z][A-Za-z0-9_]*|NS(Application|Window|View|Alert)[A-Za-z0-9_]*|UI(Application|Window|View|Alert)[A-Za-z0-9_]*))",
        "Qt/UI",
    ),
    (
        "(QNetwork[A-Za-z0-9_]*|QtNetwork|CFNetwork|NSURLSession|NWConnection|#[ \t]*include[ \t]*[<\"]curl/|CURL[A-Za-z0-9_]*)",
        "network",
    ),
    ("([Ss][Qq][Ll][Ii][Tt][Ee]3?|QSettings|NSUserDefaults|CFPreferences)", "settings/database"),
    (
        "(#[ \t]*include[ \t]*<(filesystem|fstream)>|std::filesystem|std::([io]?fstream|[io]stream)|(^|[^A-Za-z0-9_.:])(fopen|freopen|fread|fwrite|open|openat|creat|read|write|pread|pwrite)[ \t\r\n]*\\()",
        "filesystem",
    ),
    (
        "((^|[^A-Za-z0-9_])(getenv|setenv|unsetenv|putenv)[ \t\r\n]*\\(|(^|[^A-Za-z0-9_])environ([^A-Za-z0-9_]|$)|QProcessEnvironment|NSProcessInfo)",
        "environment",
    ),
    (
        "(QProcess|NSTask|posix_spawn|(^|[^A-Za-z0-9_])(system|popen|fork|exec(l|le|lp|v|ve|vp|vpe))[ \t\r\n]*\\()",
        "command/process",
    ),
    (
        "(std::(cout|cerr|clog)|(^|[^A-Za-z0-9_])(printf|fprintf|puts|fputs|perror|syslog|os_log|NSLog|qDebug|qInfo|qWarning|qCritical|qFatal)[ \t\r\n]*\\(|spdlog)",
        "logging/printing",
    ),
)


@rule("arch.macos-keychain")
def macos_keychain(g: Gate) -> Iterator[str]:
    contents = keychain(g)
    if not g.m(contents, EFFECT_EXECUTOR):
        yield say("macOS Keychain adapter requires the host effect executor")
    for pattern in (
        "#[ \t]*include[ \t]*[<\"]Security/(Security|SecItem|SecKeychain)\\.h[>\"]",
        "SecKeychainCopyDefault[ \t\r\n]*\\(",
        "SecItemAdd[ \t\r\n]*\\(",
        "SecItemCopyMatching[ \t\r\n]*\\(",
        "SecItemUpdate[ \t\r\n]*\\(",
        "SecItemDelete[ \t\r\n]*\\(",
    ):
        if not g.m(contents, pattern):
            yield say("macOS Keychain adapter must use the selected Keychain lifecycle: ", pattern)
    for constant in (
        "kSecClassGenericPassword",
        "kSecAttrService",
        "kSecAttrAccount",
        "kSecUseKeychain",
        "kSecMatchSearchList",
        "kSecUseAuthenticationUI",
        "kSecUseAuthenticationUIFail",
        "kSecReturnData",
        "kSecMatchLimit",
        "kSecMatchLimitOne",
    ):
        if not g.m(contents, f"(^|[^A-Za-z0-9_]){constant}([^A-Za-z0-9_]|$)"):
            yield say(
                "macOS Keychain adapter must retain the exact-keychain, ",
                "noninteractive, data-only query property ",
                constant,
            )
    effects = contents
    for selected in (
        "SecKeychainCopyDefault",
        "SecKeychainRef",
        "SecItemAdd",
        "SecItemCopyMatching",
        "SecItemUpdate",
        "SecItemDelete",
    ):
        effects = effects.replace(selected, "")
    if g.m(effects, "(^|[^A-Za-z0-9_])Sec(Item|Keychain)[A-Za-z0-9_]+"):
        yield say(
            "macOS Keychain adapter uses a Keychain effect outside the selected ",
            "SecKeychainCopyDefault and SecItem lifecycle",
        )
    yield from rejected(g, contents, MACOS_KEYCHAIN, MACOS_KEYCHAIN_SURFACES)


def credential_manager(g: Gate) -> str:
    keychain(g)
    return g.read(WINDOWS_CREDENTIAL_MANAGER)


WINDOWS_CREDENTIAL_SURFACES_BEFORE = (
    ("(application::decision_executor|DecisionLane|decision_lane)", "serialized decision-executor"),
    ("CRED_MAX_CREDENTIAL_BLOB_SIZE", "toolchain-varying legacy credential-blob bound"),
    (
        "(^|[^A-Za-z0-9_])(Cred(Write|Read|Delete)A?|P?CREDENTIALA?)([^A-Za-z0-9_]|$)",
        "ANSI/encoding-neutral Credential Manager",
    ),
    (
        "(^|[^A-Za-z0-9_])Cred(UI|Enumerate|FindBestCredential|GetTargetInfo|ReadDomainCredentials|WriteDomainCredentials|IsProtected|Protect|Unprotect|Rename|MarshalCredential|UnmarshalCredential)[A-Za-z0-9_]*",
        "unselected Credential Manager",
    ),
)

WINDOWS_CREDENTIAL_SURFACES_AFTER = (
    (
        "(#[ \t]*include[ \t]*[<\"](dpapi|wincrypt|ncryptprotect)\\.h[>\"]|(^|[^A-Za-z0-9_])(CryptProtectData|CryptUnprotectData|CryptProtectMemory|CryptUnprotectMemory|NCryptProtectSecret|NCryptUnprotectSecret|DATA_BLOB|NCRYPT_DESCRIPTOR_HANDLE)([^A-Za-z0-9_]|$)|Crypt32)",
        "DPAPI",
    ),
    (
        "(Windows[.:]+Security[.:]+Credentials|PasswordVault|PasswordCredential|#[ \t]*include[ \t]*[<\"]winrt/Windows\\.Security\\.Credentials\\.h[>\"])",
        "Credential Locker",
    ),
    ("(^|[^A-Za-z0-9_])CRED_PERSIST_(SESSION|ENTERPRISE)([^A-Za-z0-9_]|$)", "non-local Credential Manager persistence"),
    ("(^|[^A-Za-z0-9_])CRED_PRESERVE_CREDENTIAL_BLOB([^A-Za-z0-9_]|$)", "credential-blob preservation"),
    (
        "(^|[^A-Za-z0-9_])CRED_TYPE_(DOMAIN_PASSWORD|DOMAIN_CERTIFICATE|DOMAIN_VISIBLE_PASSWORD|GENERIC_CERTIFICATE|DOMAIN_EXTENDED|MAXIMUM|MAXIMUM_EX)([^A-Za-z0-9_]|$)",
        "non-generic credential type",
    ),
    (
        "(#[ \t]*include[ \t]*[<\"]winreg\\.h[>\"]|(^|[^A-Za-z0-9_])(Reg(Open|Create|Set|Get|Query|Delete|Close|Load|Save|Restore|Replace|Copy|Enum|Flush|Connect)[A-Za-z0-9_]*|HKEY_[A-Z0-9_]+)([^A-Za-z0-9_]|$))",
        "registry",
    ),
    (
        "(#[ \t]*include[ \t]*<(filesystem|fstream)>|std::filesystem|std::([io]?fstream|[io]stream)|(^|[^A-Za-z0-9_.:])(fopen|freopen|fread|fwrite|open|openat|creat|read|write|pread|pwrite|((Create|Open|Read|Write|Delete|Move|Copy|Replace)File)[AW]?)[ \t\r\n]*\\()",
        "filesystem",
    ),
    (
        "([Ss][Qq][Ll][Ii][Tt][Ee]3?|QSettings|ApplicationData[.:]+Current|LocalSettings|RoamingSettings)",
        "settings/database",
    ),
    (
        "((^|[^A-Za-z0-9_])(_?w?getenv|_?w?putenv|setenv|unsetenv|GetEnvironment(Strings|Variable)[AW]?|FreeEnvironmentStrings[AW]?|SetEnvironmentVariable[AW]?)[ \t\r\n]*\\(|(^|[^A-Za-z0-9_])environ([^A-Za-z0-9_]|$)|QProcessEnvironment)",
        "environment",
    ),
    (
        "(QProcess|CreateProcess(AsUser|WithLogon|WithToken)?[AW]?|ShellExecute(Ex)?[AW]?|WinExec|(^|[^A-Za-z0-9_])(system|popen|_popen|fork|exec(l|le|lp|v|ve|vp|vpe))[ \t\r\n]*\\()",
        "command/process",
    ),
    (
        "(QNetwork[A-Za-z0-9_]*|QtNetwork|WinHttp[A-Za-z0-9_]*|Internet(Open|Connect|ReadFile|WriteFile|CloseHandle)[AW]?|URLDownloadToFile[AW]?|Windows[.:]+Web[.:]+Http|HttpClient|IXMLHTTPRequest|#[ \t]*include[ \t]*[<\"]curl/|CURL[A-Za-z0-9_]*|(^|[^A-Za-z0-9_])(socket|connect|send|recv|WSA[A-Za-z0-9_]*)[ \t\r\n]*\\()",
        "network",
    ),
    (
        "(#[ \t]*include[ \t]*[<\"](Q|Qt|Windows\\.UI)|(^|[^A-Za-z0-9_])(Q[A-Z][A-Za-z0-9_]*|MessageBox[AW]?|CreateWindow(Ex)?[AW]?|DialogBox[A-Za-z0-9_]*|TaskDialog[A-Za-z0-9_]*)([^A-Za-z0-9_]|$))",
        "Qt/UI",
    ),
    (
        "(FormatMessage[AW]?|#[ \t]*include[ \t]*<format>|std::(format|vformat|to_string|to_wstring)|([io]stringstream|snprintf|sprintf|swprintf)[ \t\r\n]*\\(|QString::number|std::system_category|std::error_code)",
        "raw operating-system error formatting",
    ),
    (
        "(std::(cout|cerr|clog|wcout|wcerr|wclog)|TraceLogging[A-Za-z0-9_]*|EventWrite[A-Za-z0-9_]*|(^|[^A-Za-z0-9_])(printf|fprintf|wprintf|fwprintf|puts|fputs|perror|syslog|OutputDebugString[AW]?|ReportEvent[AW]?|qDebug|qInfo|qWarning|qCritical|qFatal)[ \t\r\n]*\\(|spdlog)",
        "logging/printing",
    ),
)


@rule("arch.windows-credential-manager")
def windows_credential_manager(g: Gate) -> Iterator[str]:
    contents = credential_manager(g)
    if not g.m(contents, EFFECT_EXECUTOR):
        yield say("Windows Credential Manager adapter requires the host effect executor")
    for pattern in (
        "#[ \t]*include[ \t]*[<\"]wincred\\.h[>\"]",
        "CredWriteW[ \t\r\n]*\\(",
        "CredReadW[ \t\r\n]*\\(",
        "CredDeleteW[ \t\r\n]*\\(",
        "CredFree[ \t\r\n]*\\(",
        "GetLastError[ \t\r\n]*\\(",
        "SecureZeroMemory[ \t\r\n]*\\(",
    ):
        if not g.m(contents, pattern):
            yield say(
                "Windows Credential Manager adapter must use the selected ",
                f"wide-character lifecycle: {pattern}",
            )
    for constant in (
        "CRED_TYPE_GENERIC",
        "CRED_PERSIST_LOCAL_MACHINE",
        "CRED_MAX_GENERIC_TARGET_NAME_LENGTH",
        "windows_credential_manager_maximum_blob_bytes",
    ):
        if not g.m(contents, f"(^|[^A-Za-z0-9_]){constant}([^A-Za-z0-9_]|$)"):
            yield say(
                "Windows Credential Manager adapter must retain the selected ",
                "generic, local-machine, bounded credential property ",
                constant,
            )
    for bound in (
        "<=[ \t\r\n]*CRED_MAX_GENERIC_TARGET_NAME_LENGTH",
        "windows_credential_manager_maximum_blob_bytes[ \t\r\n]*=[ \t\r\n]*5U[ \t\r\n]*\\*[ \t\r\n]*512U",
        "application::maximum_github_credential_bytes[ \t\r\n]*==[ \t\r\n]*windows_credential_manager_maximum_blob_bytes",
        "CredentialBlobSize[ \t\r\n]*<=[ \t\r\n]*windows_credential_manager_maximum_blob_bytes",
    ):
        if not g.m(contents, bound):
            yield say(f"Windows credential bound missing: {bound}")
    yield from rejected(g, contents, WINDOWS_CREDENTIAL_MANAGER, WINDOWS_CREDENTIAL_SURFACES_BEFORE)
    effects = contents
    for selected in ("CredWriteW", "CredReadW", "CredDeleteW", "CredFree"):
        effects = effects.replace(selected, "")
    if g.m(effects, "(^|[^A-Za-z0-9_])Cred[A-Z][A-Za-z0-9_]*"):
        yield say(
            "Windows Credential Manager adapter uses a credential effect outside ",
            "the selected CredWriteW, CredReadW, CredDeleteW, and CredFree ",
            "lifecycle",
        )
    yield from rejected(g, contents, WINDOWS_CREDENTIAL_MANAGER, WINDOWS_CREDENTIAL_SURFACES_AFTER)


LINUX_SECRET_SERVICE_PATTERNS = cmake_list(
    "#[ \t]*include[ \t]*[<\"]libsecret/secret\\.h[>\"]",
    "canonical_service_bus_name[ \t\r\n]*=[ \t\r\n]*\"org\\.freedesktop\\.secrets\"",
    "G_DEFINE_TYPE[ \t\r\n]*\\([^\\)]*non_prompting_secret_service[^\\)]*SECRET_TYPE_SERVICE[ \t\r\n]*\\)",
    "secret_service_open_sync[ \t\r\n]*\\([ \t\r\n]*non_prompting_secret_service_get_type[ \t\r\n]*\\([ \t\r\n]*\\)[ \t\r\n]*,[ \t\r\n]*c_str[ \t\r\n]*\\([ \t\r\n]*canonical_service_bus_name[ \t\r\n]*\\)[ \t\r\n]*,[ \t\r\n]*SECRET_SERVICE_NONE",
    "if[ \t\r\n]*\\([ \t\r\n]*Service[ \t\r\n]*==[ \t\r\n]*nullptr[ \t\r\n]*\\)[ \t\r\n]*\\{[ \t\r\n]*const[ \t\r\n]+auto[ \t\r\n]+failure[ \t\r\n]*=[ \t\r\n]*mapped_error[ \t\r\n]*\\([ \t\r\n]*error\\.get[ \t\r\n]*\\([ \t\r\n]*\\)[ \t\r\n]*\\)[ \t\r\n]*;",
    "failure[ \t\r\n]*==[ \t\r\n]*application::github_credential_vault_failure::[ \t\r\n]*operation_failed[ \t\r\n]*\\?[ \t\r\n]*application::github_credential_vault_failure::[ \t\r\n]*unavailable[ \t\r\n]*:[ \t\r\n]*failure",
    "g_dbus_proxy_get_name[ \t\r\n]*\\([ \t\r\n]*G_DBUS_PROXY[ \t\r\n]*\\([ \t\r\n]*Service[ \t\r\n]*\\)",
    "if[ \t\r\n]*\\([ \t\r\n]*actual_name[ \t\r\n]*==[ \t\r\n]*nullptr[ \t\r\n]*[|][|][ \t\r\n]*std::strcmp[ \t\r\n]*\\([ \t\r\n]*actual_name[ \t\r\n]*,[ \t\r\n]*c_str[ \t\r\n]*\\([ \t\r\n]*canonical_service_bus_name[ \t\r\n]*\\)[ \t\r\n]*\\)[ \t\r\n]*!=[ \t\r\n]*0[ \t\r\n]*\\)",
    "g_object_unref[ \t\r\n]*\\([ \t\r\n]*Service[ \t\r\n]*\\)[ \t\r\n]*;[ \t\r\n]*Service[ \t\r\n]*=[ \t\r\n]*nullptr[ \t\r\n]*;[ \t\r\n]*return[ \t\r\n]+std::unexpected[ \t\r\n]*\\{[ \t\r\n]*application::github_credential_vault_failure::unavailable",
    "secret_service_ensure_session_sync[ \t\r\n]*\\([ \t\r\n]*Service[ \t\r\n]*,[ \t\r\n]*nullptr[ \t\r\n]*,[ \t\r\n]*session_error\\.out[ \t\r\n]*\\([ \t\r\n]*\\)[ \t\r\n]*\\)",
    "mapped_error[ \t\r\n]*\\([ \t\r\n]*session_error\\.get[ \t\r\n]*\\([ \t\r\n]*\\)[ \t\r\n]*\\)",
    "secret_collection_for_alias_sync[ \t\r\n]*\\([^\\)]*SECRET_COLLECTION_DEFAULT[ \t\r\n]*,[ \t\r\n]*SECRET_COLLECTION_NONE",
    "production_schema_identifier[ \t\r\n]*=[ \t\r\n]*\"org\\.betterpullreview\\.github-native-credential\\.secret-service\\.v2\"",
    "integration_test_schema_identifier[ \t\r\n]*=[ \t\r\n]*\"org\\.betterpullreview\\.github-native-credential\\.secret-service\\.integration-test\\.v2\"",
    "authority_attribute[ \t\r\n]*=[ \t\r\n]*\"authority\"",
    "schema_attribute[ \t\r\n]*=[ \t\r\n]*\"xdg:schema\"",
    "g_hash_table_insert[ \t\r\n]*\\([^;]*const_cast<char\\*>[ \t\r\n]*\\([ \t\r\n]*c_str[ \t\r\n]*\\([ \t\r\n]*authority_attribute[ \t\r\n]*\\)[ \t\r\n]*\\)",
    "g_hash_table_lookup[ \t\r\n]*\\([^;]*c_str[ \t\r\n]*\\([ \t\r\n]*authority_attribute[ \t\r\n]*\\)[ \t\r\n]*\\)",
    "g_hash_table_lookup[ \t\r\n]*\\([^;]*c_str[ \t\r\n]*\\([ \t\r\n]*schema_attribute[ \t\r\n]*\\)[ \t\r\n]*\\)",
    "SECRET_SCHEMA_NONE",
    "SECRET_SCHEMA_ATTRIBUTE_STRING",
    "g_hash_table_size[^\r\n]*!=[ \t]*2U",
    "static_assert[ \t\r\n]*\\([ \t\r\n]*linux_secret_service_authority_account_bytes[ \t\r\n]*==[ \t\r\n]*574U[ \t\r\n]*\\)",
    "nibble[ \t\r\n]*<[ \t\r\n]*16U",
    "authority\\.Profile\\.value[ \t\r\n]*\\(",
    "authority\\.ProfileRevision\\.value[ \t\r\n]*\\(",
    "authority\\.Host\\.value[ \t\r\n]*\\(",
    "authority\\.Account\\.value[ \t\r\n]*\\(",
    "append_hex_u8[ \t\r\n]*\\([^\\)]*server_contract_discriminator[ \t\r\n]*\\([ \t\r\n]*authority\\.ServerContract",
    "authority\\.Hostname\\.value[ \t\r\n]*\\(",
    "static_cast<std::uint8_t>[ \t\r\n]*\\([ \t\r\n]*hostname\\.size[ \t\r\n]*\\([ \t\r\n]*\\)[ \t\r\n]*\\)",
    "index[ \t\r\n]*<[ \t\r\n]*application::maximum_github_hostname_bytes",
    "static_cast<unsigned[ \t\r\n]+char>[ \t\r\n]*\\([ \t\r\n]*hostname\\[index\\][ \t\r\n]*\\)",
    "append_hex_u8[ \t\r\n]*\\([ \t\r\n]*encoded[ \t\r\n]*,[ \t\r\n]*offset[ \t\r\n]*,[ \t\r\n]*value[ \t\r\n]*\\)",
    "binary_content_type[ \t\r\n]*=[ \t\r\n]*\"application/octet-stream\"",
    "gnome_keyring_content_type[ \t\r\n]*=[ \t\r\n]*\"text/plain\"",
    "secret_value_new[ \t\r\n]*\\(",
    "secret_value_get_content_type[ \t\r\n]*\\(",
    "recognized_content_type[ \t\r\n]*=[ \t\r\n]*content_type[ \t\r\n]*!=[ \t\r\n]*nullptr[ \t\r\n]*&&[ \t\r\n]*\\([ \t\r\n]*std::strcmp[ \t\r\n]*\\([ \t\r\n]*content_type[ \t\r\n]*,[ \t\r\n]*c_str[ \t\r\n]*\\([ \t\r\n]*binary_content_type[ \t\r\n]*\\)[ \t\r\n]*\\)[ \t\r\n]*==[ \t\r\n]*0[ \t\r\n]*[|][|][ \t\r\n]*std::strcmp[ \t\r\n]*\\([ \t\r\n]*content_type[ \t\r\n]*,[ \t\r\n]*c_str[ \t\r\n]*\\([ \t\r\n]*gnome_keyring_content_type[ \t\r\n]*\\)[ \t\r\n]*\\)[ \t\r\n]*==[ \t\r\n]*0[ \t\r\n]*\\)[ \t\r\n]*;",
    "if[ \t\r\n]*\\([ \t\r\n]*value[ \t\r\n]*==[ \t\r\n]*nullptr[ \t\r\n]*[|][|][ \t\r\n]*content_type[ \t\r\n]*==[ \t\r\n]*nullptr[ \t\r\n]*[|][|][ \t\r\n]*![ \t\r\n]*recognized_content_type[ \t\r\n]*\\)",
    "secret_value_get[ \t\r\n]*\\(",
    "secret_value_unref[ \t\r\n]*\\(",
    "application::maximum_github_credential_bytes",
    "secret_collection_search_sync[ \t\r\n]*\\(",
    "SECRET_SEARCH_ALL",
    "secret_item_create_sync[ \t\r\n]*\\(",
    "SECRET_ITEM_CREATE_REPLACE",
    "secret_item_load_secret_sync[ \t\r\n]*\\(",
    "secret_item_get_secret[ \t\r\n]*\\(",
    "secret_item_delete_sync[ \t\r\n]*\\(",
    "secret_collection_get_locked[ \t\r\n]*\\(",
    "secret_item_get_locked[ \t\r\n]*\\(",
    "prompt_sync[ \t\r\n]*=[ \t\r\n]*deny_prompt_sync",
    "prompt_async[ \t\r\n]*=[ \t\r\n]*deny_prompt_async",
    "prompt_finish[ \t\r\n]*=[ \t\r\n]*deny_prompt_finish",
    "deny_prompt_sync[^{]*\\{[^}]*dismiss_prompt[ \t\r\n]*\\([ \t\r\n]*prompt[ \t\r\n]*\\)",
    "deny_prompt_async[^{]*\\{[^}]*dismiss_prompt[ \t\r\n]*\\([ \t\r\n]*prompt[ \t\r\n]*\\)",
    "prompt_dismiss_timeout_milliseconds[ \t\r\n]*=[ \t\r\n]*[1-9][0-9']*",
    "g_dbus_proxy_call_sync[ \t\r\n]*\\([ \t\r\n]*G_DBUS_PROXY[ \t\r\n]*\\([ \t\r\n]*prompt[ \t\r\n]*\\)[ \t\r\n]*,[ \t\r\n]*\"Dismiss\"[ \t\r\n]*,[ \t\r\n]*g_variant_new[ \t\r\n]*\\([ \t\r\n]*\"\\(\\)\"[ \t\r\n]*\\)[ \t\r\n]*,[ \t\r\n]*G_DBUS_CALL_FLAGS_NO_AUTO_START[ \t\r\n]*,[ \t\r\n]*prompt_dismiss_timeout_milliseconds",
    "SECRET_ERROR_IS_LOCKED",
    "consteval[ \t\r\n]+auto[ \t\r\n]+c_str[ \t\r\n]*\\([ \t\r\n]*const[ \t\r\n]+std::string_view[ \t\r\n]+text[ \t\r\n]*\\)[ \t\r\n]*->[ \t\r\n]*const[ \t\r\n]+char\\*",
    "text\\.data[ \t\r\n]*\\([ \t\r\n]*\\)[ \t\r\n]*\\[[ \t\r\n]*text\\.size[ \t\r\n]*\\([ \t\r\n]*\\)[ \t\r\n]*\\][ \t\r\n]*!=",
    "throw[ \t\r\n]+\"a string_view handed to a libsecret entry point must be null-terminated\"",
)

LINUX_SECRET_SERVICE_SURFACES = (
    ("(application::decision_executor|DecisionLane|decision_lane)", "serialized decision-executor"),
    (
        "(SECRET_SERVICE_BUS_NAME|DBUS_SESSION_BUS_ADDRESS|XDG_RUNTIME_DIR|(^|[^A-Za-z0-9_])(g_)?(getenv|setenv|unsetenv|putenv|listenv)[ \t\r\n]*\\(|(^|[^A-Za-z0-9_])environ([^A-Za-z0-9_]|$)|QProcessEnvironment)",
        "environment/service-name redirection",
    ),
    ("SECRET_SERVICE_OPEN_SESSION", "session establishment during service open"),
    (
        "((^|[^A-Za-z0-9_])secret_service_(get|get_sync|store|store_sync|lookup|lookup_sync|clear|clear_sync|search|search_sync|unlock|unlock_sync|create_collection|create_collection_sync)([^A-Za-z0-9_]|$)|(^|[^A-Za-z0-9_])secret_password_[A-Za-z0-9_]*|SECRET_SEARCH_(UNLOCK|LOAD_SECRETS)|SECRET_COLLECTION_SESSION)",
        "global/convenience Secret Service",
    ),
    (
        "((^|[^A-Za-z0-9_])secret_(collection|service)_(create|delete|unlock)[A-Za-z0-9_]*|\"CreateCollection\"|\"DeleteCollection\"|\"Unlock\")",
        "collection creation/deletion/unlock",
    ),
    (
        "((^|[^A-Za-z0-9_])secret_(service_prompt|prompt_perform|prompt_run)[A-Za-z0-9_]*|\"Prompt\"|org\\.freedesktop\\.Secret\\.Prompt\\.Prompt)",
        "interactive prompt",
    ),
    (
        "(org\\.freedesktop\\.Secret\\.Service|(^|[^A-Za-z0-9_])g_bus_get(_sync)?[ \t\r\n]*\\(|(^|[^A-Za-z0-9_])g_dbus_proxy_new(_sync|_for_bus|_for_bus_sync)?[ \t\r\n]*\\(|(^|[^A-Za-z0-9_])GDBusConnection([^A-Za-z0-9_]|$))",
        "alternate service proxy",
    ),
    (
        "(GObjectConstructParam|g_param_spec_get_name|g_value_set_string|\"g-name\"|(^|[^A-Za-z0-9_])g_object_set(_property)?[ \t\r\n]*\\()",
        "ineffective service-name property override",
    ),
    (
        "(g_ascii_strcasecmp|g_str_has_(prefix|suffix)|(^|[^A-Za-z0-9_])(strcasecmp|strncasecmp|strncmp|strstr)[ \t\r\n]*\\(|\\.starts_with[ \t\r\n]*\\(|\\.ends_with[ \t\r\n]*\\(|\\.contains[ \t\r\n]*\\(|\"(text|application)/\\*\"|\"\\*/\\*\")",
        "broad SecretValue content-type bypass",
    ),
    (
        "(QtKeychain|QKeychain|KWallet|kwallet|(^|[^A-Za-z0-9_])gnome_keyring_[A-Za-z0-9_]*[ \t\r\n]*\\(|libgnome-keyring|secret-tool|PasswordVault|PasswordCredential)",
        "alternate credential vault",
    ),
    (
        "(#[ \t]*include[ \t]*<(filesystem|fstream)>|std::filesystem|std::([io]?fstream|[io]stream)|(^|[^A-Za-z0-9_.:])(fopen|freopen|fread|fwrite|open|openat|creat|read|write|pread|pwrite|g_file_(get|set)_contents|g_(open|fopen|mkdir|mkdir_with_parents|remove|rename|rmdir))[ \t\r\n]*\\(|(^|[^A-Za-z0-9_])(GFile|GIOChannel)([^A-Za-z0-9_]|$))",
        "filesystem",
    ),
    ("([Ss][Qq][Ll][Ii][Tt][Ee]3?|QSettings|GSettings|g_settings_|GKeyFile|g_key_file_|dconf)", "settings/database"),
    (
        "(QProcess|GSubprocess|g_subprocess_|(^|[^A-Za-z0-9_])(g_spawn[A-Za-z0-9_]*|posix_spawn|system|popen|fork|exec(l|le|lp|v|ve|vp|vpe))[ \t\r\n]*\\()",
        "command/process",
    ),
    (
        "(QNetwork[A-Za-z0-9_]*|QtNetwork|G(Socket|Resolver|NetworkAddress|InetAddress|Tls)[A-Za-z0-9_]*|g_(socket|resolver|network_address|inet_address|tls)_[A-Za-z0-9_]*|SoupSession|libcurl|#[ \t]*include[ \t]*[<\"]curl/|CURL[A-Za-z0-9_]*|(^|[^A-Za-z0-9_])(socket|connect|send|recv)[ \t\r\n]*\\(|https?://)",
        "network",
    ),
    (
        "(#[ \t]*include[ \t]*[<\"](Q|Qt|gtk/)|(^|[^A-Za-z0-9_])(Q[A-Z][A-Za-z0-9_]*|GtkWidget|GtkWindow|GtkDialog|gtk_[A-Za-z0-9_]*)([^A-Za-z0-9_]|$))",
        "Qt/UI",
    ),
    (
        "(std::(cout|cerr|clog)|(^|[^A-Za-z0-9_])(printf|fprintf|puts|fputs|perror|syslog|g_log|g_debug|g_info|g_message|g_warning|g_critical|g_print|g_printerr|qDebug|qCDebug|qInfo|qCInfo|qWarning|qCWarning|qCritical|qCCritical|qFatal)[ \t\r\n]*\\(|spdlog)",
        "logging/printing",
    ),
    (
        "(g_dbus_error_get_remote_error|g_dbus_error_strip_remote_error|g_quark_to_string|(^|[^A-Za-z0-9_])(GError[ \t]*\\*[^;\r\n]*->[ \t]*message|error->[ \t]*message)|#[ \t]*include[ \t]*<format>|std::(format|vformat|to_string)|([io]stringstream|snprintf|sprintf)[ \t\r\n]*\\()",
        "raw operating-system error formatting",
    ),
    ("(^|[^A-Za-z0-9_])[Ff]allback([^A-Za-z0-9_]|$)", "credential fallback"),
)

LINUX_SELECTED_EFFECTS = (
    "secret_collection_for_alias_sync",
    "secret_collection_get_locked",
    "secret_collection_search_sync",
    "secret_item_create_sync",
    "secret_item_delete_sync",
    "secret_item_get_attributes",
    "secret_item_get_locked",
    "secret_item_get_secret",
    "secret_item_load_secret_sync",
    "secret_service_ensure_session_sync",
    "secret_service_open_sync",
    "secret_value_get_content_type",
    "secret_value_get",
    "secret_value_new",
    "secret_value_owner",
    "secret_value_unref",
)


@rule("arch.linux-secret-service")
def linux_secret_service(g: Gate) -> Iterator[str]:
    credential_manager(g)
    contents = g.read(LINUX_SECRET_SERVICE)
    normalized = g.replace(contents, "\"[ \t\r\n]*\"", "")
    if not g.m(contents, EFFECT_EXECUTOR):
        yield say("Linux Secret Service adapter requires the host effect executor")
    for pattern in LINUX_SECRET_SERVICE_PATTERNS:
        if not g.m(normalized, pattern):
            yield say(
                "Linux Secret Service adapter must retain the selected exact, ",
                f"binary, noninteractive lifecycle: {pattern}",
            )
    flat = compact(g, contents)
    opened = find(flat, "secret_service_open_sync")
    validated = find(flat, "c_str(canonical_service_bus_name)) != 0")
    session = find(flat, "secret_service_ensure_session_sync")
    collection = find(flat, "secret_collection_for_alias_sync")
    if (
        opened < 0
        or validated < 0
        or session < 0
        or collection < 0
        or not opened < validated
        or not validated < session
        or not session < collection
    ):
        yield say(
            "Linux Secret Service session ordering invalid: open without a ",
            "session, validate the canonical name, then ensure the session",
        )
    lifecycle = substring(flat, opened, collection - opened)
    if (
        count(
            g,
            lifecycle,
            "failure[ ]*==[ ]*application::github_credential_vault_failure::[ ]*operation_failed[ ]*\\?[ ]*application::github_credential_vault_failure::[ ]*unavailable[ ]*:[ ]*failure",
        )
        != 2
    ):
        yield say(
            "Linux Secret Service failure normalization invalid: both open and ",
            "ensure-session operation failures must become unavailable",
        )
    cleanups = count(g, lifecycle, "g_object_unref[ ]*\\([ ]*Service[ ]*\\)")
    lifecycle_session = find(lifecycle, "secret_service_ensure_session_sync")
    session_error = find(lifecycle, "mapped_error(session_error.get())")
    session_cleanup = find(lifecycle, "g_object_unref(Service)", reverse=True)
    if (
        cleanups != 2
        or session_error < 0
        or session_cleanup < 0
        or not lifecycle_session < session_error
        or not session_error < session_cleanup
    ):
        yield say("Linux Secret Service ensure-session failure cleanup invalid")
    if not g.m(
        flat,
        "secret_value_new[ ]*\\([ ]*reinterpret_cast<const char\\*>[ ]*\\([ ]*bytes\\.data[ ]*\\([ ]*\\)[ ]*\\)[ ]*,[ ]*static_cast<gssize>[ ]*\\([ ]*bytes\\.size[ ]*\\([ ]*\\)[ ]*\\)[ ]*,[ ]*c_str[ ]*\\([ ]*binary_content_type[ ]*\\)[ ]*\\)",
    ):
        yield say(
            "Linux Secret Service adapter must store only application/octet-stream ",
            "SecretValue bytes",
        )
    for identifier, expected in (("binary_content_type", 3), ("gnome_keyring_content_type", 2)):
        if count(g, contents, identifier) != expected:
            yield say(
                "Linux Secret Service adapter must recognize exactly the selected ",
                "two content types without broadening storage or retrieval",
            )
    if count(g, contents, "secret_service_open_sync[ \t\r\n]*\\(") != 1:
        yield say(
            "Linux Secret Service adapter must open exactly one independently ",
            "pinned service proxy",
        )
    if count(g, contents, "secret_service_ensure_session_sync[ \t\r\n]*\\(") != 1:
        yield say(
            "Linux Secret Service adapter must ensure exactly one session after ",
            "canonical service-name validation",
        )
    if count(g, contents, "const[ \t]+auto[ \t]+service[ \t]*=[ \t]*service_proxy") != 4:
        yield say(
            "Linux Secret Service adapter must verify the selected service before ",
            "every store, retrieve, and delete item lifecycle and the store-readiness check",
        )
    yield from rejected(g, contents, LINUX_SECRET_SERVICE, LINUX_SECRET_SERVICE_SURFACES)
    if count(g, contents, "g_dbus_proxy_call_sync") != 1:
        yield say("Linux Secret Service adapter must retain exactly one bounded ", "Dismiss call")
    effects = contents
    for selected in LINUX_SELECTED_EFFECTS:
        effects = effects.replace(selected, "")
    if g.m(effects, "(^|[^A-Za-z0-9_])secret_(collection|item|password|schema|service|value)_[A-Za-z0-9_]*[ \t\r\n]*\\("):
        yield say(
            "Linux Secret Service adapter uses a libsecret effect outside the ",
            "selected open, default-collection, search, binary item lifecycle",
        )
