"""[[BPR-2575]]. Opt-in three-press course on MikeMarcin/BPR-Test only.

On macOS, run cmake --preset app-release -DBPR_BUILD_LIVE_FEEDBACK_COURSE=ON,
then cmake --build build/app-release --target test_live_feedback -j 8.
Run this file from the checkout. The owner's active gh account supplies Git
credentials to one disposable checkout. The second account reviews the
sample. The driver closes its pull request and removes its own branch.
"""
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys
import uuid

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))

from scripts.contained_temporary_support import contained_temporary_directory
from feedback_response_live_course import GitHub, THREADS, content, environment

ROOT = Path(__file__).resolve().parents[2]

REPO = 'repos/MikeMarcin/BPR-Test'
GIT_URL = 'https://github.com/MikeMarcin/BPR-Test.git'
COURSE = ROOT / 'build/app-release/live_feedback'
FIXTURE = ROOT / 'build/app-release/bpr_fixture_agent'
PATH = 'feedback_items/course.hpp'
TEXT = 'int count();\nint parse();\nint lex() { return 0; }\nint emit();\n'


def main() -> None:
    gh = shutil.which("gh")
    if not gh or not COURSE.is_file() or not FIXTURE.is_file():
        raise RuntimeError("Build the opt-in course and fixture agent and install gh first")
    if FIXTURE.resolve().name != "bpr_fixture_agent":
        raise RuntimeError("Expected the built fixture agent")
    github = GitHub(500)
    if github.api('user')['login'] != 'MikeMarcin' or github.api('user', second=True)['login'] != 'MikeMarcinTest':
        raise RuntimeError('GitHub identities do not match the designated owner and reviewer')
    branch = f'bpr-three-presses/{uuid.uuid4().hex[:12]}'
    ref = f'{REPO}/git/refs/heads/{branch}'
    created = False
    number = None
    try:
        base = github.api(f'{REPO}/branches/main')['commit']['sha']
        answer = github.api('-X', 'POST', f'{REPO}/git/refs', '-f', f'ref=refs/heads/{branch}', '-f', f'sha={base}')
        created = answer.get('ref') == f'refs/heads/{branch}'
        if not created:
            raise RuntimeError('Could not confirm the course branch')
        made = github.api('-X', 'PUT', f'{REPO}/contents/{PATH}', '-f', 'message=Add synthetic feedback course file', '-f', f'content={content(TEXT)}', '-f', f'branch={branch}')
        head = made['commit']['sha']
        pull = github.api('-X', 'POST', f'{REPO}/pulls', '-f', 'title=Disposable three-press feedback course (BPR-2575)', '-f', f'head={branch}', '-f', 'base=main', '-f', 'body=Synthetic verification of RFC-BPR-0145. Closed and branch removed when the course ends.')
        number = pull['number']
        print(f'feedback-response-driver:pull={number} head={head} branch={branch}', flush=True)
        github.api('-X', 'POST', f'{REPO}/pulls/{number}/reviews', second=True, body={
            'commit_id': head, 'event': 'REQUEST_CHANGES', 'body': 'Two lines in the synthetic feedback course.',
            'comments': [
                {'path': PATH, 'line': 1, 'side': 'RIGHT', 'body': 'Should count be public?'},
                {'path': PATH, 'line': 3, 'side': 'RIGHT', 'body': 'Give lex an input.'},
            ],
        })
        variables = {'owner': 'MikeMarcin', 'name': 'BPR-Test', 'number': number}
        before = github.graphql(THREADS, **variables)['repository']['pullRequest']
        if len(before['reviewThreads']['nodes']) != 2 or before['headRefOid'] != head:
            raise RuntimeError('The live return and its two comments are not visible')
        with contained_temporary_directory(prefix='bpr-2575-live-') as folder:
            root = Path(folder).resolve()
            worktree = root / 'worktree'
            profile = root / 'profile'
            profile.mkdir(mode=0o700)
            env = environment(False)
            for key in list(env):
                if key.startswith(('BPR_', 'GIT_')):
                    del env[key]
            env['QT_QPA_PLATFORM'] = 'offscreen'
            env['GIT_CONFIG_GLOBAL'] = os.devnull
            env['GIT_CONFIG_NOSYSTEM'] = '1'
            env['GIT_TERMINAL_PROMPT'] = '0'
            git_env = env.copy()
            def git(*args):
                return subprocess.run(['git', '-c', 'core.hooksPath=/nonexistent', '-c', 'commit.gpgsign=false', '-c', 'user.name=Course Author', '-c', 'user.email=course@example.invalid', *args], cwd=root, env=git_env, text=True, capture_output=True, timeout=90, check=True).stdout.strip()
            git('clone', '--quiet', '--single-branch', '--no-tags', '--branch', branch, GIT_URL, str(worktree))
            # The test provisions the base reference before opening. The
            # application is expected to use local refs without fetching.
            git('-C', str(worktree), 'fetch', '--quiet', 'origin', '+refs/heads/main:refs/remotes/origin/main')
            git('-C', str(worktree), 'symbolic-ref', 'refs/remotes/origin/HEAD', 'refs/remotes/origin/main')
            for name, value in [
                ('user.name', 'BPR sample author'), ('user.email', 'course@example.invalid'),
                ('credential.https://github.com.helper', '!' + shlex.quote(gh) + ' auth git-credential'),
                ('commit.gpgSign', 'false'), ('core.hooksPath', '/nonexistent'),
            ]:
                git('-C', str(worktree), 'config', '--local', name, value)
            if git('-C', str(worktree), 'rev-parse', 'HEAD') != head:
                raise RuntimeError('Unexpected checkout tip')
            command = [
                str(COURSE), '--course', 'feedback-response', '--root', str(profile),
                '--pull', str(number), '--path', str(worktree), '--login', 'MikeMarcin',
                '--agent', str(FIXTURE.resolve()), '--author', branch,
            ]
            run = subprocess.run(command, env=env, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=540)
            for line in run.stdout.splitlines():
                if line.startswith(('feedback-response:', 'live-second-account-course:', 'question:title=', 'timeout:')):
                    print(line[:220], flush=True)
            if run.returncode or 'live-second-account-course:feedback-response:pass' not in run.stdout:
                raise RuntimeError(f'Application course failed (exit {run.returncode})')
            local = git('-C', str(worktree), 'rev-parse', 'HEAD')
        after = github.graphql(THREADS, **variables)['repository']['pullRequest']
        if after['headRefOid'] != local or head == local or after['headRefName'] != branch:
            raise RuntimeError('The hosted and local revisions do not agree')
        commit = github.api(f'{REPO}/commits/{local}')
        if [parent['sha'] for parent in commit['parents']] != [head]:
            raise RuntimeError('Expected exactly one ordinary commit')
        paths = {file['filename'] for file in commit['files']}
        if PATH not in paths or paths - {PATH, 'fixture-notes.txt'}:
            raise RuntimeError('Unexpected files in the fixture commit')
        requested = github.api(f'{REPO}/pulls/{number}/requested_reviewers')
        if [user['login'] for user in requested['users']] != ['MikeMarcinTest'] or requested['teams']:
            raise RuntimeError('Expected only the test reviewer to be asked again')
        threads = {thread['id']: thread for thread in after['reviewThreads']['nodes']}
        if len(threads) != 2:
            raise RuntimeError('Unexpected conversation count')
        for original in before['reviewThreads']['nodes']:
            current = threads[original['id']]
            comments = current['comments']['nodes']
            if (current['isResolved'] or len(comments) != 2
                    or comments[0]['id'] != original['comments']['nodes'][0]['id']
                    or comments[0]['author']['login'] != 'MikeMarcinTest'
                    or comments[1]['author']['login'] != 'MikeMarcin'
                    or not comments[1]['body'].strip()):
                raise RuntimeError('Expected one author reply to each test comment, with both threads open')
        if not any(local in thread['comments']['nodes'][1]['body'] for thread in threads.values()):
            raise RuntimeError('No reply names the pushed commit')
        print(f'feedback-response-driver:verified parent={head} commit={local} replies=2 resolutions=0', flush=True)
    finally:
        try:
            if number is not None:
                closed = github.api('-X', 'PATCH', f'{REPO}/pulls/{number}', '-f', 'state=closed')
                if closed.get('state') != 'closed':
                    raise RuntimeError('Course pull request did not close')
                print(f'feedback-response-driver:closed={number}', flush=True)
        finally:
            if created:
                github.api('-X', 'DELETE', ref)
                print(f'feedback-response-driver:branch-deleted={branch}', flush=True)


if __name__ == '__main__':
    main()
