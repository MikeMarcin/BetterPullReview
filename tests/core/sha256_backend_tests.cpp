/// \file
/// \brief Every accelerated SHA-256 block function this CPU can run, and the
/// core's selected backend, against HACL* (RFC-BPR-0080 r6).
///
/// \details HACL* is the reference: formally verified, and the build's fallback.
/// The seeds are fixed, so a failure names an input that fails again.
#include "../../src/core/src/sha256_backend.hpp"
#include "bpr/core/sha256.hpp"

extern "C" {
#include <internal/Hacl_Hash_SHA2.h>
}

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	namespace backend = bpr::core::sha256_backend;
	using digest      = std::array<std::uint8_t, 32>;
	using state       = std::array<std::uint32_t, 8>;

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto random_bytes(std::mt19937_64& aRandom, const std::size_t aSize) -> std::vector<std::uint8_t>
	{
		auto result = std::vector<std::uint8_t>(aSize);
		std::ranges::generate(result, [&aRandom] { return static_cast<std::uint8_t>(aRandom()); });
		return result;
	}

	[[nodiscard]] auto reference(const std::span<const std::uint8_t> aBytes) -> digest
	{
		auto result = digest{ };
		auto input  = std::vector<std::uint8_t>{ aBytes.begin(), aBytes.end() };
		input.push_back(0U); // never an empty vector's null pointer
		Hacl_Hash_SHA2_hash_256(result.data(), input.data(), static_cast<std::uint32_t>(aBytes.size()));
		return result;
	}

	/// The digest of \p aText through one block function, padded here.
	[[nodiscard]] auto digest_through(const backend::block_function aBlocks, const std::string_view aText) -> digest
	{
		auto message = std::vector<std::uint8_t>{ aText.begin(), aText.end() };
		message.push_back(0x80U);
		message.resize((message.size() + 8U + 63U) / 64U * 64U);
		const auto bits = std::uint64_t{ aText.size() } * 8U;
		for (std::size_t index = 0U; index < 8U; ++index) {
			message[message.size() - 1U - index] = static_cast<std::uint8_t>(bits >> (8U * index));
		}
		auto words = state{ };
		// The initial hash value of FIPS 180-4, 5.3.3, taken from HACL*.
		Hacl_Hash_SHA2_sha256_init(words.data());
		aBlocks(words.data(), message.data(), message.size() / 64U);
		auto result = digest{ };
		for (std::size_t index = 0U; index < result.size(); ++index) {
			result[index] = static_cast<std::uint8_t>(words[index / 4U] >> (24U - 8U * (index % 4U)));
		}
		return result;
	}

	[[nodiscard]] auto hex(const digest& aDigest) -> std::string
	{
		static constexpr std::string_view digits = "0123456789abcdef";
		auto                              text   = std::string{ };
		for (const auto byte : aDigest) {
			text.push_back(digits[byte >> 4U]);
			text.push_back(digits[byte & 0x0fU]);
		}
		return text;
	}

	void test_known_answers(const std::string_view aName, const backend::block_function aBlocks)
	{
		const auto known = std::vector<std::pair<std::string, std::string_view>>{
			{ "", "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855" },
			{ "abc", "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad" },
			{ "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq", "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1" },
			{ "abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu", "cf5b16a778af8380036ce59e7b0492370b249b11e8f07a51afac45037afee9d1" },
			{ std::string(1000000U, 'a'), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0" },
		};
		for (const auto& [message, answer] : known) {
			expect(hex(digest_through(aBlocks, message)) == answer, std::string{ aName } + ": the FIPS 180-4 example of " + std::to_string(message.size()) + " bytes");
		}
	}

	/// Any state, any data, any alignment, one to 33 blocks and one long run:
	/// the same next state, and nothing written outside it.
	void test_against_hacl(const std::string_view aName, const backend::block_function aBlocks)
	{
		auto       random  = std::mt19937_64{ 0x5eed'0080U }; // NOLINT(bugprone-random-generator-seed)
		const auto compare = [&](const std::size_t aCount, const std::size_t aOffset) {
			const auto data     = random_bytes(random, aOffset + aCount * 64U);
			const auto kept     = data; // NOLINT(performance-unnecessary-copy-initialization): shows the block function wrote nothing here.
			auto       expected = state{ };
			std::ranges::generate(expected, [&random] { return static_cast<std::uint32_t>(random()); });
			auto guarded = std::array<std::uint32_t, 10>{ 0x0bad'c0deU };
			guarded[9]   = 0x0bad'c0deU;
			std::ranges::copy(expected, guarded.begin() + 1);
			backend::hacl_blocks(expected.data(), data.data() + aOffset, aCount);
			aBlocks(guarded.data() + 1, data.data() + aOffset, aCount);
			expect(std::ranges::equal(expected, std::span{ guarded }.subspan(1U, 8U)) && guarded[0] == 0x0bad'c0deU && guarded[9] == 0x0bad'c0deU && data == kept,
				   std::string{ aName } + ": " + std::to_string(aCount) + " blocks at offset " + std::to_string(aOffset) + " match HACL*");
		};
		for (std::size_t count = 1U; count <= 33U; ++count) {
			for (std::size_t offset = 0U; offset < 17U; ++offset) {
				compare(count, offset);
			}
		}
		compare(4096U, 3U);
	}

	/// The core's own digests, one-shot and streamed in random pieces, for
	/// every length through sixteen blocks and random ones to 64 KiB.
	void test_core_against_hacl()
	{
		auto       random  = std::mt19937_64{ 0x5eed'0081U }; // NOLINT(bugprone-random-generator-seed)
		const auto compare = [&](const std::size_t aSize) {
			const auto data     = random_bytes(random, aSize);
			const auto expected = reference(data);
			expect(bpr::core::sha256(data) == expected, "the core's digest of " + std::to_string(aSize) + " bytes matches HACL*");
			auto stream = bpr::core::sha256_stream{ };
			auto rest   = std::span{ data };
			while (!rest.empty()) {
				const auto take = std::min<std::size_t>(rest.size(), random() % 200U);
				stream.update(rest.first(take));
				rest = rest.subspan(take);
			}
			auto copy = stream;
			expect(stream.finish() == expected && copy.finish() == expected, "the core's streamed digest of " + std::to_string(aSize) + " bytes matches HACL*");
		};
		for (std::size_t size = 0U; size <= 1024U; ++size) {
			compare(size);
		}
		for (auto round = 0; round < 200; ++round) {
			compare(random() % 65536U);
		}
	}
}

int main()
{
	test_known_answers("hacl", &backend::hacl_blocks);
	auto names = std::string{ };
	for (const auto& [name, blocks] : backend::accelerated()) {
		test_known_answers(name, blocks);
		test_against_hacl(name, blocks);
		names += (names.empty() ? "" : ",") + std::string{ name };
	}
#if defined(BPR_TEST_ACCELERATED_SHA256)
	expect(!names.empty(), "every Mac runs an accelerated block function");
#endif
	test_against_hacl("selected", &backend::hash_blocks);
	test_core_against_hacl();
	std::cout << "core-sha256-backend-tests:pass accelerated=" << (names.empty() ? "none" : names) << '\n';
	return EXIT_SUCCESS;
}
