# Contributing

PRs are welcome, AI-assisted ones too. One rule: **test your change on a real console before you open the PR.** Untested PRs are closed.
"It compiles" is not a test. If you can't test something, open an issue instead and describe the idea.

## What a PR needs

- **Console:** which model you tested on, and which version of the system.
- **Test:** what you did and what happened. Try what your change could break as well, not only what it fixes.
- **One change per PR,** and you can explain what it does and why, whoever or whatever wrote it.
- **AI:** if you used it, say so in the commit (`Assisted-by: <model>`).

Depending on what you change:

| Change | Also needed |
|---|---|
| Speed | Numbers before and after, same settings, on a console that has cooled down. It throttles above about 80 C |
| GPU driver | The picture is still the same: compare images from before and after |
| Kernel, boot loader | Several cold starts, and sleep and wake |
| Clocks, voltages, heat | A long run under full load, with the highest temperature |

Patches live in `patches/`, made with `git format-patch`. How to build: [`docs/build.md`](docs/build.md).

Don't send files from the stock system, closed drivers, games or BIOS files.

## Helping without code

Tell us whether it starts on your Smart Pro, in an issue. So far it has been tested on a single one. For bugs, run "Bug report" in Ports and attach
the result.
