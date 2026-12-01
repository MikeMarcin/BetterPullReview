// RFC-BPR-0036 owner amendment 2 ([[BPR-1562]], [[BPR-1563]], [[BPR-1564]]):
// fenced code blocks, their languages, diff line marks and suggested-change
// rows. GitHub's own answers are the fixtures under
// tests/fixtures/markdown/code-blocks-v1 (`*.github.html`, Markdown API in gfm
// mode); this course reads them and compares.

#include "../support/synthetic_review_report.hpp"
#include "bpr/core/markdown_code.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <regex>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#ifndef BPR_MARKDOWN_CODE_FIXTURES
	#error "BPR_MARKDOWN_CODE_FIXTURES must name the code-blocks fixture directory"
#endif

namespace {
	using namespace bpr::core;

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	auto read(const std::string& aName) -> std::string
	{
		auto file = std::ifstream{ std::string{ BPR_MARKDOWN_CODE_FIXTURES } + "/" + aName, std::ios::binary };
		expect(file.good(), "fixture opens: " + aName);
		return { std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{ } };
	}

	auto unescape(std::string aText) -> std::string
	{
		for (const auto& [from, to] : std::vector<std::pair<std::string, std::string>>{ { "&lt;", "<" }, { "&gt;", ">" }, { "&quot;", "\"" }, { "&#39;", "'" }, { "&amp;", "&" } }) {
			for (auto at = aText.find(from); at != std::string::npos; at = aText.find(from, at + to.size())) {
				aText.replace(at, from.size(), to);
			}
		}
		return aText;
	}

	void scanning()
	{
		const auto blocks = scan_markdown_fenced_code("text\n\n```cpp\nint a;\n\tint b;\n```\n\n~~~ py title\nx = 1\n~~~~\n\n    ```\n    not a fence\n    ```\n");
		expect(blocks.size() == 2U, "two fences; indented code holds none");
		expect(blocks[0].Info == "cpp" && blocks[0].Lines == std::vector<std::string>{ "int a;", "\tint b;" } && blocks[0].Closed, "backtick block keeps its tab");
		expect(blocks[1].Info == "py title" && blocks[1].text() == "x = 1" && blocks[1].Closed, "tilde block closes on a longer fence");
		expect(blocks[1].Ordinal == 1U, "ordinals follow document order");

		const auto nested = scan_markdown_fenced_code("> ```js\n> a();\n>\n> b();\n> ```\n\n- item\n\n  ```go\n  x := 1\n    y := 2\n  ```\n1. ```rust\n   fn f() {}\n   ```\n- > ```sh\n  > ls\n  > ```\n");
		expect(nested.size() == 4U, "fences in quotes, items and an item's quote");
		expect(nested[0].Lines == std::vector<std::string>{ "a();", "", "b();" }, "quote markers removed, blank quote line kept");
		expect(nested[1].Lines == std::vector<std::string>{ "x := 1", "  y := 2" }, "item indentation removed, deeper kept");
		expect(nested[2].Info == "rust" && nested[2].Lines == std::vector<std::string>{ "fn f() {}" } && nested[2].Closed, "fence on the item's own line");
		expect(nested[3].Info == "sh" && nested[3].Lines == std::vector<std::string>{ "ls" }, "a quote inside an item");

		const auto ends = scan_markdown_fenced_code("> ```\n> inside\noutside\n```c\nopen\n");
		expect(ends.size() == 2U && !ends[0].Closed && ends[0].Lines == std::vector<std::string>{ "inside" }, "a quote that ends ends its fence");
		expect(!ends[1].Closed && ends[1].Lines == std::vector<std::string>{ "open", "" }, "an unclosed fence runs to the end");

		const auto indented = scan_markdown_fenced_code("  ```\n  a\n b\nc\n   ```\n");
		expect(indented.size() == 1U && indented[0].Lines == std::vector<std::string>{ "a", "b", "c" }, "the fence's indentation is removed from its lines");

		const auto shapes = scan_markdown_fenced_code("``` `x\nfoo\n``\nnot\n``\n\n```\r\ncrlf\r\n```\r\n");
		expect(shapes.size() == 1U && shapes[0].Lines == std::vector<std::string>{ "crlf" }, "backtick info with a backtick, short fences, CRLF");

		const auto shorter = scan_markdown_fenced_code("````\n```\nstill code\n````\n");
		expect(shorter.size() == 1U && shorter[0].Lines == std::vector<std::string>{ "```", "still code" }, "a shorter fence does not close");

		auto many = std::string{ };
		for (auto index = 0; index < 600; ++index) {
			many += "```\nx\n```\n";
		}
		expect(scan_markdown_fenced_code(many).size() == markdown_code_blocks_per_body, "blocks per body bounded");
		expect(scan_markdown_fenced_code(std::string(40U, '>') + " ```\n").empty(), "deep nesting holds no fence");
		expect(scan_markdown_fenced_code("").empty() && scan_markdown_fenced_code("\n\n").empty(), "empty bodies");
	}

	/// [[BPR-2464]]. The render budgets count the syntax the parser reads: a
	/// review report renders, and nesting and long inline runs still refuse.
	void render_budget()
	{
		using enum markdown_render_refusal;
		// The owner's report kept its source: its code's indentation counted
		// as nesting, and unpaired `[` in separate paragraphs added up.
		for (const auto findings : { std::size_t{ 1U }, std::size_t{ 4U }, std::size_t{ 20U }, std::size_t{ 45U } }) {
			const auto report = bpr::test::synthetic_review_report(findings);
			expect(markdown_render_refusal_of(report) == none, "a review report renders: " + std::to_string(findings) + " findings, " + std::to_string(report.size()) + " bytes");
		}
		expect(bpr::test::synthetic_review_report(20U).size() > 20'000U, "the report is sized like a long real one");
		const auto aligned = std::string(68U, ' ') + ".priority = packet.priority,";
		expect(markdown_render_refusal_of("```cpp\n" + aligned + "\n```\n") == none, "a code line's indentation is its text");
		expect(markdown_render_refusal_of("- item\n\n  ```cpp\n" + std::string(2U, ' ') + aligned + "\n  ```\n") == none, "in an item as well");
		expect(markdown_render_refusal_of("text\n\n" + aligned + "\n") == nesting_or_formatting, "the same indentation outside a fence is refused");
		auto ranges = std::string{ };
		for (auto index = 0; index < 20; ++index) {
			ranges += "The half-open range [" + std::to_string(index) + ", 9) differs.\n\n";
		}
		expect(markdown_render_refusal_of(ranges) == none, "an unpaired bracket stops counting at its paragraph's end");
		expect(markdown_render_refusal_of("```\n" + std::string(40U, '[') + "\n" + std::string(40U, '|') + "\n" + std::string(4'000U, '*') + "\n" + std::string(4'000U, '_') + "\n" + std::string(4'000U, '~') + "\n```\n") == none,
			   "a fence's brackets, pipes and formatting characters are literal");

		// Still refused: nesting and inline work the parser does.
		expect(markdown_render_refusal_of(std::string(17U, '[') + "nested") == nesting_or_formatting, "open brackets in a paragraph");
		auto paragraph = std::string{ };
		for (auto index = 0; index < 17; ++index) {
			paragraph += "line [" + std::to_string(index) + "\n";
		}
		expect(markdown_render_refusal_of(paragraph) == nesting_or_formatting, "open brackets across one paragraph's lines");
		expect(markdown_render_refusal_of(std::string(65U, ' ') + "deep") == nesting_or_formatting, "deep leading whitespace");
		expect(markdown_render_refusal_of(std::string(9U, '>') + "quote") == nesting_or_formatting, "deep quotes");
		expect(markdown_render_refusal_of(std::string(33U, '|')) == table, "a wide table row");
		auto inline_run = std::string{ };
		for (auto index = 0; index < 3; ++index) {
			inline_run += std::string(3'000U, '*') + "\n\n";
		}
		expect(markdown_render_refusal_of(inline_run) == nesting_or_formatting, "a long run of formatting characters");
		expect(markdown_render_refusal_of(std::string(65'537U, 'x')) == source_bytes, "the byte bound");
		expect(markdown_render_refusal_of(std::string(4'097U, 'x')) == lines, "the line-length bound");
		auto tall = std::string{ "```\n" };
		for (auto index = 0; index < 2'100; ++index) {
			tall += "x\n";
		}
		expect(markdown_render_refusal_of(tall) == lines, "a fence's lines still count toward the line bound");
		auto exact = std::string{ };
		for (auto index = 0; index < 2'048; ++index) {
			exact += "x\n";
		}
		expect(markdown_render_refusal_of(exact) == none, "a final line feed starts no line");

		// A line the fence's container does not hold is outside the fence.
		expect(markdown_render_refusal_of("- ```\n" + std::string(9U, '>') + " quote\n") == nesting_or_formatting, "an item's fence ends at an unindented line");
		expect(markdown_render_refusal_of("> ```\n  " + std::string(17U, '[') + "x\n") == nesting_or_formatting, "a quote's fence ends at a line without its marker");
		expect(markdown_render_refusal_of("> ```\n> " + std::string(9U, '>') + std::string(17U, '[') + "x\n") == none, "a quote's fence holds markers past its own as text");
		expect(markdown_render_refusal_of("```\n```\n" + std::string(17U, '[') + "x\n") == nesting_or_formatting, "after its closing fence");
		expect(markdown_render_refusal_of("    ```\n    " + std::string(17U, '[') + "x\n") == nesting_or_formatting, "indented code opens no fence, so its text still counts");
		expect(markdown_render_refusal_of(std::string(40U, '>') + " ```\n" + std::string(40U, '>') + " x\n") == nesting_or_formatting, "containers past the scan's depth open no fence");
	}

	void languages()
	{
		expect(markdown_code_language_of("cpp").Selector == "code.cpp", "cpp");
		expect(markdown_code_language_of("C++ {.x}").Selector == "code.cpp", "case and attributes");
		expect(markdown_code_language_of("cpp,python").Selector == "code.cpp", "cut at a comma");
		expect(markdown_code_language_of(".cpp").Selector == "code.cpp", "an extension");
		expect(markdown_code_language_of("cmake").Selector == "CMakeLists.txt", "CMake by its file name");
		expect(markdown_code_language_of("diff").Kind == markdown_code_kind::diff && markdown_code_language_of("PATCH").Kind == markdown_code_kind::diff, "diff kinds");
		expect(markdown_code_language_of("suggestion").Kind == markdown_code_kind::suggestion, "suggestion");
		expect(markdown_code_language_of("Suggestion").Kind == markdown_code_kind::plain, "suggestion is written in lower case");
		for (const auto* info : { "", "text", "plaintext", "nohighlight", "{cpp}", "c++11", "python3.11", "cobol-ish", "console", "txt", "mermaid" }) {
			expect(markdown_code_language_of(info).Kind == markdown_code_kind::plain, std::string{ "plain: " } + info);
		}

		// GitHub's answer for every info string of the fixture.
		const auto html  = read("languages.github.html");
		const auto entry = std::regex{ R"re(<p dir="auto"><code class="notranslate">([^<]*)</code>(?: \(form\))?</p>\s*<(div class="highlight highlight-([^"]+)"|pre|section|math-renderer))re" };
		auto       seen  = 0;
		for (auto it = std::sregex_iterator{ html.begin(), html.end(), entry }; it != std::sregex_iterator{ }; ++it) {
			const auto info     = unescape((*it)[1].str());
			const auto scope    = (*it)[3].str();
			const auto language = markdown_code_language_of(info);
			++seen;
			if (scope.empty()) {
				expect(language.Kind == markdown_code_kind::plain, "GitHub leaves plain: " + info);
			} else if (scope == "source-diff") {
				expect(language.Kind == markdown_code_kind::diff, "GitHub marks as diff: " + info);
			} else if (scope != "text-shell-session" && scope != "text-adblock") {
				// Every other language GitHub colours is in the table; the two
				// above have no packaged definition and stay plain on purpose.
				expect(language.Kind == markdown_code_kind::language, std::string{ "GitHub colours " }.append(info).append(" (").append(scope).append(")"));
			}
		}
		expect(seen == 147, "the fixture's info strings were read: " + std::to_string(seen));
	}

	auto kinds(const std::string_view aLine) -> std::string
	{
		auto result = std::string{ };
		for (const auto& mark : markdown_diff_marks(aLine)) {
			static constexpr std::string_view names[] = { "mi1", "md", "mc", "mdr", "c1", "ms" };
			result += std::string{ names[static_cast<int>(mark.Kind)] } + ":" + std::string{ aLine.substr(mark.Begin, mark.Length) } + ";";
		}
		return result;
	}

	void diff_lines()
	{
		// Every line of every diff block in GitHub's rendering, against the
		// marks: each top-level `pl-*` span is one mark of that class.
		const auto markdown = read("diff.md") + read("diff-probe.md");
		const auto html     = read("diff.github.html") + read("diff-probe.github.html");
		auto       expected = std::vector<std::string>{ };
		const auto blocks   = std::regex{ R"re(<div class="highlight highlight-source-diff"[^>]*><pre class="notranslate">([\s\S]*?)</pre></div>)re" };
		for (auto it = std::sregex_iterator{ html.begin(), html.end(), blocks }; it != std::sregex_iterator{ }; ++it) {
			auto       text  = (*it)[1].str();
			auto       line  = std::string{ };
			const auto flush = [&] {
				expected.push_back(line);
				line.clear();
			};
			auto rest = std::string_view{ text };
			while (!rest.empty()) {
				if (rest.starts_with("<span class=\"pl-")) {
					const auto cls  = rest.substr(16U, rest.find('"', 16U) - 16U);
					auto       body = rest.substr(rest.find('>') + 1U);
					// Inner spans repeat the class over the sign; the outer one names the run.
					auto depth = 1;
					auto inner = std::string{ };
					auto at    = std::size_t{ 0U };
					while (depth > 0) {
						if (body.substr(at).starts_with("<span")) {
							++depth;
							at = body.find('>', at) + 1U;
						} else if (body.substr(at).starts_with("</span>")) {
							--depth;
							at += 7U;
						} else {
							inner += body[at++];
						}
					}
					line += std::string{ cls } + ":" + unescape(inner) + ";";
					rest = body.substr(at);
				} else if (rest.front() == '\n') {
					flush();
					rest.remove_prefix(1U);
				} else if (rest.front() == '<') {
					rest.remove_prefix(rest.find('>') + 1U);
				} else {
					rest.remove_prefix(1U);
				}
			}
			flush();
		}
		auto actual = std::vector<std::string>{ };
		for (const auto& block : scan_markdown_fenced_code(markdown)) {
			if (markdown_code_language_of(block.Info).Kind != markdown_code_kind::diff) {
				continue;
			}
			for (const auto& line : block.Lines) {
				actual.push_back(kinds(line));
			}
		}
		expect(actual.size() == expected.size() && actual.size() >= 40U, "every diff line compared: " + std::to_string(actual.size()) + " of " + std::to_string(expected.size()));
		for (std::size_t index = 0U; index < actual.size(); ++index) {
			expect(actual[index] == expected[index], "diff line " + std::to_string(index) + ": ours " + actual[index] + " GitHub " + expected[index]);
		}
		expect(markdown_diff_marks(" context").empty() && markdown_diff_marks("").empty(), "context and empty lines are unmarked");
	}

	void suggestions()
	{
		const auto suggested = std::vector<std::string>{ "\t\tauto next  = read_snapshot_unlocked();" };
		const auto context   = markdown_suggestion_context{ .FirstLine = 9U, .Lines = { "\t\tauto next  = read_snapshot();" } };
		const auto rows      = markdown_suggestion_rows(suggested, context);
		expect(rows.size() == 2U && !rows[0].Added && rows[1].Added && rows[0].Number == 9U && rows[1].Number == 9U, "one removed then one added, numbered from the line");
		expect(rows[0].Text.substr(rows[0].ChangedBegin, rows[0].ChangedEnd - rows[0].ChangedBegin) == "read_snapshot", "changed word removed, as GitHub marks it");
		expect(rows[1].Text.substr(rows[1].ChangedBegin, rows[1].ChangedEnd - rows[1].ChangedBegin) == "read_snapshot_unlocked", "changed word added, as GitHub marks it");

		const auto three = markdown_suggestion_rows(std::vector<std::string>{ "a;", "Snapshot   = snapshot{ };", "c;" },
													markdown_suggestion_context{ .FirstLine = 23U, .Lines = { "a;", "Snapshot   = { };", "c;" } });
		expect(three.size() == 6U && three[2].Number == 25U && three[5].Number == 25U, "every line removed and added, no context rows");
		expect(three[0].ChangedBegin == three[0].ChangedEnd && three[3].ChangedBegin == three[3].ChangedEnd, "an unchanged pair marks nothing");
		expect(three[1].ChangedBegin == three[1].ChangedEnd, "nothing of the removed line is marked when only words were added");
		expect(three[4].Text.substr(three[4].ChangedBegin, three[4].ChangedEnd - three[4].ChangedBegin) == "snapshot", "only the added word is marked");

		const auto inserted = markdown_suggestion_rows(std::vector<std::string>{ "a", "b", "c" }, markdown_suggestion_context{ .FirstLine = 17U, .Lines = { "a", "c" } });
		expect(inserted.size() == 5U && inserted[4].Number == 19U, "added rows numbered on from the first line");
		for (const auto& row : inserted) {
			expect(row.ChangedBegin == row.ChangedEnd, "unequal counts mark no words");
		}
		const auto deletion = markdown_suggestion_rows({ }, markdown_suggestion_context{ .FirstLine = 4U, .Lines = { "#include <utility>" } });
		expect(deletion.size() == 1U && !deletion[0].Added && deletion[0].Number == 4U, "an empty suggestion removes the line");
		const auto alone = markdown_suggestion_rows(suggested, std::nullopt);
		expect(alone.size() == 1U && alone[0].Added && !alone[0].Number && alone[0].ChangedBegin == alone[0].ChangedEnd, "without context, added rows alone");
	}
	/// [[BPR-1753]], owner look v004: the language inline code about
	/// a change is coloured as.
	void inline_code_language()
	{
		const auto selector = [](std::vector<std::string> aPaths) { return markdown_inline_code_selector(aPaths); };
		expect(selector({ "src/engine/renderer.cpp", "src/engine/renderer.hpp", "docs/notes.md", "CMakeLists.txt" }) == "code.cpp", "a C++ change colours inline code as C++");
		expect(selector({ "include/engine.h", "src/engine.cpp" }) == "code.cpp", "a header is C++'s when C++ is there");
		expect(selector({ "include/engine.h", "src/engine.c" }) == "code.c", "and C's otherwise");
		expect(selector({ "README.md", "config/app.yaml", "package.json" }).empty(), "prose and data alone leave inline code plain");
		expect(selector({ "a.py", "b.ts", "c.py", "d.ts" }) == "code.py", "the earliest language wins a tie");
		expect(selector({ }).empty() && selector({ "Makefile", ".gitignore" }).empty(), "no extension, no language");
	}

	/// [[BPR-2277]] (owner, 2026-11-19: "it doesn't seem like
	/// `Target.resize` is getting highlighting here"). The spans the C++
	/// grammar gives a mention: the access as an operator, the names plain.
	void inline_code_members()
	{
		using role       = appearance_role;
		const auto roles = [](const token_span_list& aSpans) {
			auto text = std::string{ };
			for (const auto& span : aSpans) {
				text += std::to_string(span.Column) + "+" + std::to_string(span.Length) + ":" + std::string{ stable_name(span.Role) } + " ";
			}
			return text;
		};
		const auto dot = token_span_list{ { .Line = 0U, .Column = 6U, .Length = 1U, .Role = role::syntax_operator } };
		expect(roles(markdown_inline_code_members("Target.resize", dot)) == "0+6:syntax_variable 6+1:syntax_operator 7+6:syntax_variable ", "`Target.resize`: the object and its member are named");
		const auto arrow = token_span_list{ { .Line = 0U, .Column = 4U, .Length = 2U, .Role = role::syntax_operator } };
		expect(roles(markdown_inline_code_members("node->next", arrow)) == "0+4:syntax_variable 4+2:syntax_operator 6+4:syntax_variable ", "`->` is member access too");
		const auto call = token_span_list{ { .Line = 0U, .Column = 0U, .Length = 6U, .Role = role::syntax_normal },
										   { .Line = 0U, .Column = 6U, .Length = 1U, .Role = role::syntax_operator },
										   { .Line = 0U, .Column = 7U, .Length = 6U, .Role = role::syntax_function },
										   { .Line = 0U, .Column = 13U, .Length = 2U, .Role = role::syntax_operator } };
		expect(roles(markdown_inline_code_members("Target.resize()", call)) == "0+6:syntax_variable 6+1:syntax_operator 7+6:syntax_function 13+2:syntax_operator ",
			   "a call keeps the classifier's function, and a plain span under a member gives way");
		const auto keyword = token_span_list{ { .Line = 0U, .Column = 0U, .Length = 4U, .Role = role::syntax_keyword }, { .Line = 0U, .Column = 4U, .Length = 2U, .Role = role::syntax_operator } };
		expect(roles(markdown_inline_code_members("this->Width", keyword)) == "0+4:syntax_keyword 4+2:syntax_operator 6+5:syntax_variable ", "a keyword keeps its colour");
		expect(roles(markdown_inline_code_members("uExposure", { })).empty(), "a name alone is not member access");
		expect(roles(markdown_inline_code_members("1.5e3", { { .Line = 0U, .Column = 0U, .Length = 5U, .Role = role::syntax_number } })) == "0+5:syntax_number ", "a number is not a member");
		expect(roles(markdown_inline_code_members("a...b", { })).empty(), "an ellipsis is not access");
		for (const auto* file : { "README.md", "renderer.cpp", "notes.txt", "src/engine/renderer.cpp", "render/", "tonemap.frag" }) {
			expect(markdown_inline_code_members(file, { }).empty(), std::string{ "a file's name is not member access: " } + file);
		}
		expect(markdown_inline_code_members("a.b\nc.d", { }).empty(), "text over lines is left as it came");
	}

	/// Owner, 2026-11-24: "Why does the sha always get weird syntax
	/// highlights here". A mention that is not code is never classified; code
	/// is coloured whole or not at all.
	void inline_code_reads_as_code()
	{
		for (const auto* plain : { "betterpullreview-agent-9dbd6144...",
								   "betterpullreview-agent-9dbd6144",
								   "9dbd6144",
								   "9cbc5b604",
								   "ae9afba09c1e2f3a4b5c6d7e8f9a0b1c2d3e4f5a",
								   "commit 9cbc5b604 on main",
								   "src/engine/renderer.cpp",
								   "src/engine/renderer.cpp:12-13",
								   "src\\engine\\renderer.cpp",
								   "render/",
								   "README.md",
								   "renderer.cpp",
								   "https://github.com/MikeMarcin/BPR-Test/pull/4",
								   "www.example.com",
								   "1.2.3",
								   "6.12.1-rc1",
								   "v6.12",
								   "clang-format",
								   "kebab-case-name",
								   "--preset dev",
								   "-j 8",
								   "",
								   "  " }) {
			expect(!markdown_inline_code_reads_as_code(plain), std::string{ "not code, so plain: " } + plain);
		}
		for (const auto* code : { "Target.resize",
								  "node->next",
								  "diagnostic::invalid_calibration",
								  "validate(scale, bias, gamma)",
								  "std::vector<int>",
								  "int64_t",
								  "uExposure",
								  "deadbeef",
								  "1234567",
								  "0x1F",
								  "0xDEADBEEF12",
								  "1.5e3",
								  "1e-5f",
								  "n-1",
								  "x - 1",
								  "a...b",
								  "this->Width",
								  "Review this pull request" }) {
			expect(markdown_inline_code_reads_as_code(code), std::string{ "code, so asked for: " } + code);
		}

		using role          = appearance_role;
		const auto owner    = std::string_view{ "betterpullreview-agent-9dbd6144..." };
		const auto numbered = token_span_list{ { .Line = 0U, .Column = 16U, .Length = 1U, .Role = role::syntax_operator },
											   { .Line = 0U, .Column = 22U, .Length = 1U, .Role = role::syntax_operator },
											   { .Line = 0U, .Column = 23U, .Length = 11U, .Role = role::syntax_number } };
		expect(markdown_inline_code_spans(owner, numbered).empty(), "the owner's workspace name: the grammar's number inside it is not drawn");
		const auto prose = token_span_list{ { .Line = 0U, .Column = 7U, .Length = 4U, .Role = role::syntax_keyword } };
		expect(markdown_inline_code_spans("Review this pull request", prose).empty(), "prose with one keyword in it stays plain");
		const auto declaration = token_span_list{ { .Line = 0U, .Column = 0U, .Length = 5U, .Role = role::syntax_keyword }, { .Line = 0U, .Column = 6U, .Length = 3U, .Role = role::syntax_keyword } };
		expect(markdown_inline_code_spans("const int", declaration) == declaration, "words that are all coloured are code");
		const auto dot = token_span_list{ { .Line = 0U, .Column = 6U, .Length = 1U, .Role = role::syntax_operator } };
		expect(markdown_inline_code_spans("Target.resize", dot) == markdown_inline_code_members("Target.resize", dot) && markdown_inline_code_spans("Target.resize", dot).size() == 3U,
			   "code keeps its colours and its member access");
		const auto number = token_span_list{ { .Line = 0U, .Column = 0U, .Length = 7U, .Role = role::syntax_number } };
		expect(markdown_inline_code_spans("1234567", number) == number, "a number is coloured whole");
		expect(markdown_inline_code_spans("src/engine/renderer.cpp", dot).empty(), "a path is never coloured, whatever arrives");
		// The body's fenced code keeps its language beside such a mention.
		const auto fenced = scan_markdown_fenced_code("The workspace is `betterpullreview-agent-9dbd6144...`.\n\n```cpp\nint x = 0x1F;\n```\n");
		expect(fenced.size() == 1U && markdown_code_language_of(fenced[0].Info).Kind == markdown_code_kind::language && markdown_code_language_of(fenced[0].Info).Selector == "code.cpp",
			   "a fenced block with a language is still coloured");
	}
} // namespace

int main()
{
	scanning();
	render_budget();
	languages();
	diff_lines();
	suggestions();
	inline_code_language();
	inline_code_members();
	inline_code_reads_as_code();
	std::cout << "markdown-code-tests:pass\n";
	return EXIT_SUCCESS;
}
