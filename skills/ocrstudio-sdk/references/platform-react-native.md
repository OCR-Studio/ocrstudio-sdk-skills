# React Native

Package: `OCRStudioSDK-React-Native` = npm package `ocrstudiosdk` (built with react-native-builder-bob, TurboModule
`Ocrstudiosdk` with old-architecture fallback). Native side reuses the Android Java binding and the iOS
OCRStudioCore/OCRStudioKit sources. Docs: `doc/REACT-NATIVE_README.md`; example app: `example/`.

## JS API (`src/index.tsx` → `OCRStudioSDKModule`)

| Method | Purpose |
|---|---|
| `init(signature): Promise` | Loads the engine (bundled config) and stores the signature. **Await it before any other call.** |
| `initSettings({ mode, mask: string[], options: {...} }): Promise` | Sets `target_group_type`, `target_masks`, session options for the next recognition. |
| `startRecognition(): Promise<Object>` | Opens the native camera screen (Android `CameraActivity`, iOS `OCRStudioSDKViewController`), resolves with the result (null if cancelled). |
| `fileRecognition(uri): Promise<Object>` | Recognizes an image given as `file:///...` URI or base64 data string. |
| `faceComparison(faceA, faceB): Promise<Number>` | Face matching; resolves the similarity. |
| `getVersion()`, `engineDescription()` | Version string, `Description()` JSON. |
| `setLabelText(text)`, `setNativeTimeout(ms)` | Camera UI label, native timeout. |

Commented-out in the spec: `startRecognitionVAuth`, `startLiveness`, custom crop - extending the module means editing
`src/NativeOcrstudiosdk.ts` (codegen spec), Android `OcrstudiosdkModuleImpl.java` + `newarch/oldarch` modules and iOS
`ios/OCRStudioSDK.mm`, then `yarn prepack`.

The JS API is high-level: there is no direct access to sessions, delegates or result objects; results arrive as plain
objects built natively. If the app needs more (two-sided, liveness, NFC `ProcessData`), extend the native module using the
Android/iOS references.

## Install into an app

- Do **not** `yarn link`/`npm link` (known Gradle problems). Copy the package into the app (e.g. `vendor/ocrstudiosdk`)
  and reference it (`"ocrstudiosdk": "file:./vendor/ocrstudiosdk"`), or publish it to a private registry.
- Android: native libs in `android/src/main/jniLibs/<abi>/`, jar in `android/src/main/libs/`, config in
  `android/src/main/assets/config/*.ocr`. Module SDK levels (minSdk/compileSdk/targetSdk): see
  `Ocrstudiosdk_*` in `android/gradle.properties` (overridable from the root project ext).
- iOS: `bundle install && bundle exec pod install` in `ios/`. The podspec vendors `ios/OCRStudio/Sources/ocrstudiosdk.xcframework`,
  compiles the Core/Kit `.mm` sources, and ships the config as resource bundle `ocrresources` (`ios/config/*.ocr`).
  Fix the placeholder `s.source` before publishing the pod. Add `NSCameraUsageDescription` (and photo library) to the app's Info.plist.
- New architecture: Android `newArchEnabled=true` in `gradle.properties`; iOS `RCT_NEW_ARCH_ENABLED=1 bundle exec pod install`.

## Signature

- `init(signature)` takes the signature from JS. Do not hard-code it in the JS bundle (plain text in the app). Fetch it from
  the customer's backend at runtime or move it into native code (`security.md`).

## Session activation (required)

Assume the delivery requires session activation: every session the module creates is locked until it is unlocked
(`IsLocked()` → `UnlockRequest()` → activation server → `Unlock()`, see `session-workflows.md` §10). The module ships
this flow unfinished on both platforms - complete it before recognition can work:
- Android: in `android/src/main/java/ai/ocrstudio/sdk/module/lib/Session.java` the unlock calls are commented out right
  after every `CreateSession` (there are several); uncomment all of them and implement `Engine.getActivationKey(dynKey)`.
- iOS: `OCRStudioSDKDidUnlockRequest:withCompletionHandler:` in `ios/OCRStudioSDK.mm` (between the
  `BEGIN/END: DYNAMIC_ACTIVATION` markers) is compiled in, but its `actUrl` and `apiKey` are empty strings. It also
  logs the activation reply with `NSLog` - remove that line.
- The shipped code posts `{"action":"activate_id_session","message":<request>}` with an `X-API-Key` header and reads
  `message` from the JSON reply. Do not put the URL and key into the app: point the request at the customer's backend,
  which adds the key and relays it to the activation server.
- Map a failed activation to a rejected Promise with a clear error, so the JS side can tell it apart from "nothing recognized".

## Updating SDK binaries

Android: replace `jniLibs/*`, `libs/*.jar`, `assets/config/*.ocr`. iOS: replace `ios/OCRStudio` (Core, Kit, xcframework)
and `ios/config`, then `pod install`.

## Notes

- Android `fileRecognition` runs synchronously on the native-module thread (the executor is commented out) - large images
  block other native module calls; move it to an executor if that matters.
