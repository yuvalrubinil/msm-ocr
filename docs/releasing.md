# Releasing a version

A push to `main` with a new version in `package.json` publishes it. A push without one only runs the tests.

**1. Release notes**

Write what changed under `## [Unreleased]` in `CHANGELOG.md`, for app developers: **Added**, **Changed**, **Fixed**, **Known limitations**. Then:

```sh
npm run release 0.2.0
```

It sets the version, moves your notes under `0.2.0` and adds the benchmark table. Read `CHANGELOG.md`.

**2. Commit and push**

```sh
git add -A
git commit -m "Release 0.2.0"
git push
```

**3. npm: GitHub does it**

On the Actions tab, the Release workflow runs every check on every platform (benchmark, Android, iOS, React Native). Only if all pass, it publishes `0.2.0` to npm, tags the commit `v0.2.0`, and makes the GitHub Release with your notes. If anything fails, nothing is published: fix it and push again.

## Versions

- `0.2.0`: something new, or apps must change something. `0.1.1`: fixes only.
- `0.2.0-rc.1`: a try-out. It's published as `next`, so only `npm install msm-ocr@next` gets it.
- A version number can be published only once. A bad one: release a fixed version, then `npm deprecate msm-ocr@0.2.0 "Broken, use 0.2.1"`.

## The checks

Each runs by itself when its files change, and all of them before a release. The Mac jobs (iOS) run only on `main`: on another branch, such as `dev`, start them on the Actions tab with **Run workflow**.

- `benchmark.yml`: the pipeline's tests, and the benchmark table compared with the last release
- `android.yml`: builds the Kotlin SDK and its example
- `ios.yml`: tests Core.swift on Linux, then builds and tests the Swift SDK on a Mac
- `react-native.yml`: the TypeScript, then the example app on Android and on iOS

## Once

On npmjs.com: msm-ocr → **Settings** → **Trusted Publisher** → GitHub Actions, user `yuvalrubinil`, repository `msm-ocr`, workflow `release.yml`. That lets GitHub publish without a password.
