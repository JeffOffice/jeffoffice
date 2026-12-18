# JeffOffice: rules for every contributor

JeffOffice is a GPL-3.0 office suite (Qt 6, C++17, CMake): JeffPub, JeffDeck, JeffWrite, and JeffCrunch, built on shared libraries in `libs/`. Read this file before you change anything. Each rule has a reason; where a program can check a rule, the pull request check named "house rules" fails the pull request when it is broken (`tools/check_house_rules.py`, which prints the rule's name from this file).

## Who posts
- All of the project's work on GitHub (commits pushed, branches, issues, comments, pull requests, reviews, and merges) is posted under the project's own account, `jeffoffice-bot`, and no other. No personal account appears on the repository. The check fails a pull request opened by another login, or with a commit whose GitHub author or committer is another login.

## Commits
- Author and commit as `JeffOffice LLC <info@jeffoffice.com>` (set both the author and the committer). Sign off every commit with `git commit -s` (the sign-off check requires it; see CONTRIBUTING.md).
- Add no `Co-Authored-By` line and no "generated with" line or tool trailer.
- Keep the subject under 65 characters. Say what changed and why in the body, in plain words. Several small commits are better than one large one.

## Public text
- Everything is public: code comments, commit messages, issue and pull request titles and text, Help, release notes, and file names. Write plain American English that a person who is not a programmer understands, and use the Oxford comma ("A, B, and C"). British spellings read as errors to our readers. The check reads added prose lines and pull request text for common ones.
- Never write the name of another company or of its product, anywhere public, issue and pull request titles included. Do not borrow another program's well-known wording either (use "Level 1 text", not another program's menu or dialog wording). The refused words are listed in `tools/house_rules_words.txt`. The only exception is the table of program IDs in `libs/office/ole/progids.inc`, which is never shown, and the fixed addresses and format names that file formats require. Test data written in code uses plain words ("Kind", "Heading 1"), not those names.
- Commit messages and pull request titles and text carry no session link, no "generated with" line, and nothing about how the project is built and tested behind the scenes (the automatic checks, build machines, private scripts and folders, test collections): say what changed for the person using the program. The check refuses them.
- Text shown to a person goes through `tr()` or `QCoreApplication::translate`. Do not name features with coined names.
- Do not copy designs, templates, themes, icons, text, or code from another company. The project is GPL, and the license must stay clean.

## Files
- Never edit `LICENSE` or `ADDITIONAL-TERMS.md`.
- Do not add test collections, downloaded files, fonts, files made by other companies' programs, or anyone's private documents. Build test files in code. A small hand-made sample goes only in `tests/data/`. The check refuses document, archive, media, and key file kinds elsewhere, and any added file over 1 MB (25 MB under `resources/` and `third_party/`).
- Never edit `translations/*.ts` by hand: the translation run owns them.
- Add no new counted (`%n`) messages. They need plural forms in every language, and a count can usually be worded another way.
- Add no new third-party dependency, and no Rust or Java, without the owner's word. A new folder in `third_party/` or a download at build time counts as a dependency.

## Code
- Threads are `jp::WorkThread`. Never use `thread_local`, `std::thread`, or `std::async`, and keep no process-wide mutable counters that threads share: a `thread_local` object crashes on Windows when its thread ends.
- Build a feature once in `libs/` and give it to every app that has that feature. Layers reach down only (`libs/base`, `draw`, `text`, `office`, `shell`, `page`, `flow`, then `apps`): `tools/check_layers.py` checks it.
- Match the code around yours: naming, idiom, and sparse comments. Anything a file can multiply is bounded where it is built: fix repeated work first (read once, cache), and use a limit only for what has no other bound. A limit is a named constant at least 10 times above what real files use, and past it you leave out the excess and say so, never fail the whole file. Recursion has a depth counter.
- Text shown to a person must never be passed to a label, tip, or message box that may read it as markup (`tools/check_plain_text.py`).

## Tests
- Write the test first and see it fail. Every test passes alone and in any order, leaves no state behind (restore any style sheet, font, palette, or locale you set, and delete what you create), and never depends on time: no fixed sleep and no wall-clock limit. Wait with `QTRY_VERIFY` and `QTRY_COMPARE`, and bound counted work, not seconds.
- Tests run on Windows, macOS, and Linux: compute expected positions from the laid-out line's own metrics, never from one machine's fonts, and compare numbers from `pow`, `exp`, or `log` to 15 digits.
- A feature that draws a picture has a test that renders the picture and checks its pixels. Counting objects or menu entries proves nothing. Compare pictures with `python3 tools/compare_pictures.py`, never your own compare.
- A limit's test must fail when the limit is removed. A save or open claim is proved through the program's own save or open path, in every format.
- Register every new test program in `tools/gate.sh` and `tools/ci_targets.sh` (`tools/check_suite_lists.py` checks it).

## How to work
1. Claim an issue before you write code: assign yourself or add the label "in progress". Do not take an issue labeled "lead": those are large items the project's lead keeps.
2. One issue per small pull request. The pull request text says "Fixes #N".
3. Never merge with a red or skipped required check. If a check fails, fix the cause; do not skip or weaken the check.
4. A risky change needs a review from a second account before it is merged: a file reader, shared code under `libs/`, or about 300 changed lines or more.
5. Releases, tags, and the list of what version 1 must have belong to the lead and the owner. Do not create them or change them.
6. Do not add a download, a new network use, or a dependency. Never read, print, or commit a secret (a token, key, or login).
