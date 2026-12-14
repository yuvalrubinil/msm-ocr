# Releasing to npm

Do these on `dev`, in this order. Replace `0.2.0` with the new version.

**1. Write the release notes**

In `CHANGELOG.md`, under `## [Unreleased]`, write what changed. Save the file.

**2. Set the version**

```sh
npm run release 0.2.0
```

This puts `0.2.0` in `package.json` and moves your notes under `## [0.2.0]`.

**3. Commit and push `dev`**

```sh
git add -A
git commit -m "Release 0.2.0"
git push
```

**4. Test iOS**

On GitHub → **Actions** → **iOS** → **Run workflow** → branch `dev` → **Run workflow**.
Then the same for **React Native**.
Wait until both are green ✅.

**5. Merge into `main`**

```sh
git checkout main
git merge dev
git push
git checkout dev
```

**6. Wait**

On GitHub → **Actions** → **Release**. When it's green ✅, `0.2.0` is on npm.

If anything is red ❌, nothing was published: fix it on `dev`, push, and do step 5 again.

**If the benchmark is worse than the release before** (run again on the same photos), the release stops. `npm run release` warns you first. To release anyway: on GitHub → **Actions** → **Release** → **Run workflow** → branch `main` → tick **allow-worse** → **Run workflow**.

## Version numbers

- `0.2.0-rc.1`: a try-out, for `npm install msm-ocr@next`
- `0.2.0`: a real release, for `npm install msm-ocr`
- Each number can be used only once.

## Only the first time

On npmjs.com → msm-ocr → **Settings** → **Trusted Publisher**: GitHub Actions, user `yuvalrubinil`, repository `msm-ocr`, workflow `release.yml`.
