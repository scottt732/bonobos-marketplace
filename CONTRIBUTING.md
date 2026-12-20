# Contributing

- Every app is a folder in `apps`. The README says how to build and try it.
- Start commits with `fix:` (1.0.0 becomes 1.0.1), `feat:` (1.1.0) or `feat!:` (2.0.0). Don't change `version` in
  `app.json` yourself: a pull request that does it appears after the merge.
- Put logic that needs no screen in its own file, with a test in `apps/<id>/test/run.sh` that runs on a computer.
- Say on which device you tried it.
- Keep names of your own devices, addresses and passwords out of the code. Let people pick or type them.
