# The SDK

A camera screen that other developers add to their app. They open it, the user scans, they get the exercises.

| | How it's opened | Full guide |
|---|---|---|
| **Kotlin** | `registerForActivityResult(ScanMath()) { exercises -> }` | [Android](../src/sdk/android/README.md) |
| **Swift** | `MathScanner { exercises in }` | [iOS](../src/sdk/ios/README.md), not built on a Mac yet |
| **React Native** | `const exercises = await scanMath()` | [React Native](../src/sdk/react-native/README.md) |

Each exercise has its `latex`, and `edited`: did the user change what was read? The LaTeX is described in [to_json](to_json.md). For now the check screen draws a power flat, `5 ^ 2`, and a remainder's `\;` as `;`.

## What the user sees

```
Camera ──tap the box──▶ Fix it ──Use Exercise──▶ List ──Confirm──▶ back to the app
  ▲                                               │
  └───────────────── Scan More ───────────────────┘
```

- **Camera:** shows the exercise in the middle of the picture. Tapping another one selects it, and follows it as the phone moves.
- **Fix it:** a keypad, for when something was read wrong. It has `< >` and `≈` keys; tap an empty circle, then press `<`, `>` or `=` to fill it.
- **List:** everything scanned so far. Tap one to fix it again, or ✕ to remove it.

## How it's built

```
   React Native          opens one of the two
     │       │
     ▼       ▼
  Kotlin   Swift         camera and screens, native on each
     │       │
     ▼       ▼
     shared C++          same behavior on both
         │
         ▼
   vision pipeline       reads the picture
```

| Folder in `src/sdk/` | What's in it |
|---|---|
| `android/` | Kotlin scanner, and an example app |
| `ios/` | Swift scanner, and an example app |
| `react-native/` | Thin wrapper around both, and an example app |
| `shared/` | `focus` picks and follows an exercise, `editor` fixes one |

## Good to know

- **A steady picture:** one frame can misread a digit, so `focus` shows what most of the last 5 frames agree on.
- **One thread for reading:** the engine always runs on the same thread, which never ends. Otherwise the C++ libraries can crash the app on Android.
- **After changing the C++ or Kotlin:** run `npm run android` in the root, or React Native keeps using the old build.
