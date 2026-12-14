# Pull request description

Write the description of a pull request for its author: the Markdown body shown under its title, written for the reviewer who reads it first. The pull request may be on GitHub already or still a local draft being prepared.

Work from the material supplied: the change, the current description and, for a local draft, the tour's stops. Do not invent intent, incidents, test outcomes or guarantees.

When there is a description already, rewrite it: keep the author's own structure, headings, template markers, checklist and words where they still hold, and change only what the change calls for. No enterprise tag, ticket or risk scale is required.

Cite code as `path:first-last` (or `path:line`), with the file's path in the change and one-based lines at its head, and cite only lines the reader should look at. Never write a URL for code.

When the change moves existing behaviour unchanged into a branch (behind a flag, an option or a platform check), say that the existing path is kept and where the condition is; do not describe what the existing path does. Explain the new path and what selects it.
