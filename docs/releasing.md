# Releasing a version

From your last change to `npm install msm-ocr`. You commit and tag; GitHub Actions checks, builds and publishes.

> **Not set up yet.** This is how releasing will work once the release plan is done. Until then, these are missing: the `LICENSE` and `CHANGELOG.md` files, the new `release.sh` (today it only builds the files on your machine), `.github/workflows/release.yml`, and `"private": true` is still in `package.json`. CI (`ci.yml`) and the benchmark already work.

## Once, before the first release

1. An account on [npmjs.com](https://www.npmjs.com), with two-factor authentication.
2. npm only lets a package that already exists trust GitHub, so the first version goes up from your machine: `npm login`, then publish a pre-release: `npm publish --tag next` with version `0.1.0-rc.1`.
3. On npmjs.com, in the package's settings, add a **trusted publisher**: GitHub Actions, repository `yuvalrubinil/msm-ocr`, workflow `release.yml`. From then on, GitHub publishes with no password or token stored anywhere.

## Every release

**1. Write the release notes, with the work**

Add them as you work, so they go in with the changes they describe. The commit that gets the tag must contain its own notes, so that the tag, its `CHANGELOG.md` and the npm package all say the same thing. A tag that's been pushed shouldn't be moved.

In `CHANGELOG.md`, under `## [Unreleased]`, say what changed for an app developer: **Added**, **Changed**, **Fixed**, **Removed**, **Known limitations**. A change that breaks apps goes first under Changed, marked **Breaking:**, with what to do.

**2. Commit the work and its notes, and let CI check them**

```sh
git status                      # look before adding: nothing secret, no stray files
git add -A
git commit -m "Read fractions with a calculation on top"
git push
```

Wait for the CI run on GitHub to pass: the tests, and the benchmark (no exercise that was read right got worse). Its summary page shows the benchmark table compared with the last release.

**3. Start the release**

```sh
npm run release 0.2.0
```

It stops if the working tree isn't clean, if you're not on `main`, or if a test or the benchmark fails. Then it:
- sets the version in `package.json`
- turns `[Unreleased]` into `[0.2.0] - <today>`, with the benchmark table compared with the last release
- keeps the benchmark's results for this version (`benchmark.py --release 0.2.0`, see [the benchmark](benchmark.md))
- commits "Release 0.2.0", and tags it `v0.2.0`

Nothing has left your machine yet. Read the commit; if something's wrong, `git tag -d v0.2.0 && git reset --hard HEAD~1`, and start again.

**4. Push the tag: this is the release**

```sh
git push && git push origin v0.2.0
```

The tag starts `release.yml` on GitHub. It checks that the tag and `package.json` agree, runs everything CI runs, builds the Android library, checks the package (the model and both `.so` files are in, nothing extra), and then:
- publishes to npm, with provenance: npm shows that this package was built from this commit
- makes a GitHub Release with the notes from `CHANGELOG.md`, the npm `.tgz`, and `msm-ocr-kotlin-0.2.0.zip` for Kotlin apps

**5. Check it**

- npmjs.com/package/msm-ocr shows 0.2.0, the README and the provenance badge.
- In a fresh React Native app: `npm install msm-ocr@0.2.0`, build for Android, and scan a worksheet.

## Versions

While it's 0.x: `0.2.0` when apps get something new or must change something, `0.1.1` for fixes only. To try a release first, tag `v0.2.0-rc.1`: it's published as `next`, so `npm install msm-ocr` doesn't get it, only `npm install msm-ocr@next`.

## If something goes wrong

- **Before the tag is pushed:** delete the tag and the commit (step 3), fix, start again.
- **The release workflow failed:** nothing was published. Fix it, delete the tag (`git push origin :v0.2.0`, `git tag -d v0.2.0`), and tag again.
- **A bad version is on npm:** publish a fixed one (`0.2.1`), and mark the bad one: `npm deprecate msm-ocr@0.2.0 "Broken, use 0.2.1"`. npm never lets a version number be used twice, even after unpublishing.
