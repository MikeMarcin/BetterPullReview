#!/bin/sh
# [[BPR-2672]]. The attended look of Author's Edit view: its line numbers,
# Find, and Find and Replace. The author worktree (make_author_worktree.sh)
# with one more unstaged edit: src/endpoint.cpp grown past a hundred lines, so
# the gutter has three digits, its marks show what was added, and a word such
# as "port" is found many times. Nothing is committed or pushed.
# Usage, from the source tree: make_edit_find_look.sh ROOT.
set -eu
mkdir -p "$1"
root="$(cd "$1" && pwd)"
here="$(cd "$(dirname "$0")" && pwd)"
sh "$here/make_author_worktree.sh" "$root"
cat > "$root/engine/src/endpoint.cpp" <<'CPP'
#include "net/endpoint.hpp"

#include <charconv>
#include <string>

namespace demo::net {

namespace {

constexpr auto lowest_port  = std::uint32_t{ 1 };
constexpr auto highest_port = std::uint32_t{ 65535 };

// A port named by its service, for the few the tools accept by name.
struct named_port
{
    std::string_view Name;
    std::uint16_t    Port;
};

constexpr named_port named_ports[] = {
    { "http", 80 },
    { "https", 443 },
    { "ssh", 22 },
    { "postgres", 5432 },
    { "redis", 6379 },
};

auto port_by_name(std::string_view aName) -> std::optional<std::uint16_t>
{
    for (const auto& named : named_ports) {
        if (named.Name == aName) {
            return named.Port;
        }
    }
    return std::nullopt;
}

auto is_digit(char aCharacter) -> bool
{
    return aCharacter >= '0' && aCharacter <= '9';
}

} // namespace

auto parse_port(std::string_view aText) -> std::optional<std::uint16_t>
{
    auto value = std::uint32_t{ };
    const auto* const end = aText.data() + aText.size();
    const auto [stop, error] = std::from_chars(aText.data(), end, value);
    if (error != std::errc{ } || stop != end) {
        return std::nullopt;
    }
    if (value < lowest_port || value > highest_port) {
        return std::nullopt;
    }
    return static_cast<std::uint16_t>(value);
}

auto parse_service(std::string_view aText) -> std::optional<std::uint16_t>
{
    // Digits are a port number; anything else must be a service's name.
    if (!aText.empty() && is_digit(aText.front())) {
        return parse_port(aText);
    }
    return port_by_name(aText);
}

auto parse_endpoint(std::string_view aText) -> std::optional<endpoint>
{
    const auto colon = aText.rfind(':');
    if (colon == std::string_view::npos) {
        return std::nullopt;
    }
    const auto port = parse_service(aText.substr(colon + 1));
    if (!port) {
        return std::nullopt;
    }
    return endpoint{ std::string{ aText.substr(0, colon) }, *port };
}

auto parse_endpoints(std::string_view aText) -> std::vector<endpoint>
{
    // A comma-separated list: every valid address is kept, in order.
    auto result = std::vector<endpoint>{ };
    while (!aText.empty()) {
        const auto comma = aText.find(',');
        const auto item  = aText.substr(0, comma);
        if (auto parsed = parse_endpoint(item)) {
            result.push_back(std::move(*parsed));
        }
        if (comma == std::string_view::npos) {
            break;
        }
        aText.remove_prefix(comma + 1);
    }
    return result;
}

auto format_endpoint(const endpoint& aEndpoint) -> std::string
{
    auto text = aEndpoint.Host;
    text += ':';
    text += std::to_string(aEndpoint.Port);
    return text;
}

auto same_port(const endpoint& aLeft, const endpoint& aRight) -> bool
{
    return aLeft.Port == aRight.Port;
}

auto is_privileged(const endpoint& aEndpoint) -> bool
{
    // Ports below 1024 need a privileged process on most systems.
    return aEndpoint.Port < 1024;
}

auto default_endpoint() -> endpoint
{
    return endpoint{ "localhost", 8080 };
}

}
CPP
