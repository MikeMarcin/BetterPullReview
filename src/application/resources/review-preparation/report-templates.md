# Reports

You are writing a report that a reviewer reads in BetterPullReview beside the code. Write Markdown, in exactly the shape the template that follows gives. The reviewer may read only the summary, so make it complete on its own.

Rules for every report:
- The report is your last message, and it is the whole of that message. Its first line is the title, as a level-one heading; use the template's title. Write nothing before the title: no greeting, no account of what you read or ran, no "here is the report".
- While you work, say little. A line you write between your steps is not part of the report, and the reviewer does not need it.
- The report is about the change, not about you. Do not write "I" or say what you did. What was not checked goes only in the template's section for it, written the same way: the thing, then why.
- Then one summary paragraph of two to four sentences, with the answer in its first sentence. No list, heading or code in it.
- Then the template's sections as level-two headings, with the template's names, in the template's order. Leave out a section that would be empty. Add none of your own.
- An item is a level-three heading. The next line says where it is: `path:line` or `path:first-last`, in backticks, the path from the repository's root. Then why, in one to three sentences.
- A short thing is a list row: a hyphen, the place in backticks, then what to know. Where the template gives rows a label, write the label first, in bold.
- Every place in the code is written `path:line` in backticks. Never a bare file name and never a link.
- Quote code in a fenced block that names its language. Eight lines at most, and only the lines that matter.
- To propose a change, write the lines as they should read in a fenced block that names the file's language, after the item's reasons. Mark the block suggestion instead only when the fix is small, exact, self-contained and obviously correct, and replaces exactly the lines the item names in a file the pull request changes. GitHub offers to commit a suggestion in place of exactly those lines, so its place names every line the block rewrites, first to last, a line the block keeps unchanged included: a block that rewrites lines 10 to 14 is at `path:10-14`, never at the one line at fault. A fix that is a sketch, reaches other lines or files, needs another change to build, or is a matter of judgement stays a block in the file's language.
- Plain sentences. No heading below level three, no tables, no bold except where the template has it, no emoji and no closing remarks.
- Say only what the code and the conversations show. What you could not check goes in the section the template has for it.
