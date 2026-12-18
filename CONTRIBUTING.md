# Contributing to JeffOffice

Thank you for helping. The best way to help is to report a fault or an idea as an issue: say what you did, what happened, and what you expected. Issues are welcome from everyone.

Code changes are made under the project's own account, `jeffoffice-bot`. Pull requests from other accounts are not accepted at this time, and the "house rules" check fails them. If you have a fix in mind, describe it in an issue. The rest of this page says how the project's own changes are made and signed.

## The rule: sign off every commit

JeffOffice uses the **Developer Certificate of Origin (DCO)**, version 1.1. By adding a sign-off line to a commit, you certify the statements below. Add it with:

```
git commit -s -m "Fix the page margin check"
```

This adds a line at the end of the commit message:

```
Signed-off-by: Your Name <you@example.com>
```

Use your legal name, or the name you are publicly known by, and an email address you can be reached at. The project's own account signs as `JeffOffice LLC <info@jeffoffice.com>`. Anonymous sign-offs are not accepted. To sign off commits you already made, run `git commit --amend -s` (the last one) or `git rebase --signoff` (several). A pull request with unsigned commits will not be merged. An automatic check on every pull request looks for the sign-off.

## Developer Certificate of Origin, Version 1.1

Copyright (C) 2004, 2006 The Linux Foundation and its contributors.

Everyone is permitted to copy and distribute verbatim copies of this license document, but changing it is not allowed.

```
Developer's Certificate of Origin 1.1

By making a contribution to this project, I certify that:

(a) The contribution was created in whole or in part by me and I
    have the right to submit it under the open source license
    indicated in the file; or

(b) The contribution is based upon previous work that, to the best
    of my knowledge, is covered under an appropriate open source
    license and I have the right under that license to submit that
    work with modifications, whether created in whole or in part
    by me, under the same open source license (unless I am
    permitted to submit under a different license), as indicated
    in the file; or

(c) The contribution was provided directly to me by some other
    person who certified (a), (b) or (c) and I have not modified
    it.

(d) I understand and agree that this project and the contribution
    are public and that a record of the contribution (including all
    personal information I submit with it, including my sign-off) is
    maintained indefinitely and may be redistributed consistent with
    this project or the open source license(s) involved.
```

## What this means for you

- **Your code stays yours.** You keep the copyright in your contribution. JeffOffice LLC does not take ownership.
- **The license is the project's:** the GNU GPL version 3, with the project's Additional Terms (ADDITIONAL-TERMS.md). By signing off, you agree that your contribution is shared under the License together with those Additional Terms, and you authorize JeffOffice LLC to apply them to it.
- **Provenance.** We keep a record of who contributed what, and that each person says they have the right to share it. This protects you, other users, and JeffOffice LLC.

## What we ask you not to submit

- Code, text, images, fonts, or data copied from a program or source whose license is not compatible with the GPL version 3, or whose license you cannot check.
- Anything from a proprietary product, including code, icons, templates, or fonts, and anything you have seen only under a confidentiality agreement.
- Text or code produced by an AI tool or other generator that you have not reviewed and understood. You may use such tools, but your sign-off covers the result: you certify that you have the right to submit it, and you are responsible for it as if you wrote it. Say in the pull request if a large part was generated.
- Personal data or secrets (passwords, keys, tokens, real customer data) in code, tests, or sample files.

## The rules for pull requests

The full list is in `CLAUDE.md` at the top of the repository; it is written for anyone, person or program. In plain words:

- **One account posts.** All of the project's work on GitHub (commits pushed, branches, issues, comments, pull requests, reviews, and merges) is posted under the project's own account, `jeffoffice-bot`. A pull request opened by another account, or holding a commit whose GitHub author or committer is another account, fails an automatic check.
- **Commits.** Author and commit as `JeffOffice LLC <info@jeffoffice.com>`, sign off every commit (above), add no `Co-Authored-By` or "generated with" line, and keep the subject under 65 characters.
- **Words.** Write plain American English with the Oxford comma ("A, B, and C") in code comments, issue and pull request titles and text, Help, and notes. Never name another company or its product anywhere public, and do not borrow another program's well-known wording. The refused words are listed in `tools/house_rules_words.txt`.
- **Behind the scenes.** Commit messages and pull request titles and text leave out session links, "generated with" lines, and how the project is built and tested (automatic checks, build machines, private scripts and folders, test collections). Say what changed for the person using the program.
- **Files.** Never edit `LICENSE` or `ADDITIONAL-TERMS.md`. Do not add test collections, downloaded files, or anyone's private documents; a small hand-made sample goes only in `tests/data/`. Do not edit `translations/*.ts` by hand, and add no new counted (`%n`) messages.
- **Code.** Threads are `jp::WorkThread` (no `thread_local`). Build a feature once in `libs/` for every app that has it. Add no new third-party dependency, and no Rust or Java, without the owner's word.
- **Tests.** Write the test first. A test passes alone and in any order, leaves nothing behind, and never depends on time or on one machine's fonts. A feature that draws a picture has a test that checks the picture's pixels. Register each new test program in `tools/gate.sh` and `tools/ci_targets.sh`.
- **Working.** Claim an issue before you start (assign yourself or add the label "in progress"), and leave issues labeled "lead" alone. Make one small pull request per issue, and write "Fixes #N" in it. Never merge with a red or skipped required check. A risky change (a file reader, shared code under `libs/`, or about 300 changed lines or more) needs a review from a second account first. Releases, tags, and the list of what version 1 must have belong to the project's lead and owner.

The "house rules" check on every pull request tests what a program can test (commit identity and text, refused words, British spellings, protected and oversized files, the account) and names the rule it found broken. The reviewer tests the rest.

## Where the rest of the rules live

Coding style, tests, and the build are in `CLAUDE.md`, the repository's README, and docs. Trademark rules for forks are in the Trademark Policy. Questions: info@jeffoffice.com.

## Reporting a security problem

Please do not open a public issue. Email info@jeffoffice.com with "Security" in the subject, what you found, and how to reproduce it. We will reply within 7 days, keep you informed, and credit you when the fix is released unless you prefer not to be named.
