Fetch the pull request's target branch from the worktree's remote for the target repository, then merge it into the checked-out branch. Resolve conflicts while preserving both branches' intent, and commit the merge. Run focused checks where practical. If a resolution needs the author's judgment, stop and leave the merge unfinished.

Do not push; the author pushes the result from Author. If the branch is already up to date, say so. Report the result, any conflicts you resolved and the checks you ran.
