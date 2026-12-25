# Flutter

Package: `OCRStudioSDK-Flutter` = Dart FFI plugin `ocrstudiosdk_flutter` over the **C API**.
Dart/Flutter versions: `pubspec.yaml`; Android `minSdk` and the iOS deployment target: the plugin's and the example's
platform build files (Swift Package Manager integration is enabled in the example).
Docs: `doc/FLUTTER_README.md` (note: its factory names are outdated - see below). Example: `example/`.

## Add to an app

```yaml
# pubspec.yaml of the app
dependencies:
  ocrstudiosdk_flutter:
    path: ../vendor/ocrstudiosdk_flutter      # copy of the package folder (or a private git/pub server)
flutter:
  assets:
    - assets/config/                          # exactly one *.ocr
    - assets/kyc_config.json                  # optional, two-sided
```
Native binaries live inside the plugin and are linked automatically:
- Android: `android/src/main/jniLibs/<abi>/libcocrstudiosdk.so` (arm64-v8a, armeabi-v7a, x86_64).
- iOS: `ios/ocrstudiosdk_flutter/cocrstudiosdk.xcframework`; the plugin's `Package.swift` passes
  `-Wl,-u,_ocrstudiosdk_c_api_anchor` so the statically linked C API is not stripped - keep it if you repackage.
Import only the public API: `import 'package:ocrstudiosdk_flutter/external.dart';`

## API (actual names, from `lib/`)

| Class | Members |
|---|---|
| `OCRStudioSDKInstance` | `createFromBuffer(Uint8List config, Map initParams)`, `createFromPath`, `createStandalone`, `description`, static `libraryVersion`, `createSession(String signature, Map<String,Object?> params)`, `dispose()` |
| `OCRStudioSDKSession` | `processImage(img)`, `processData(Map json)`, `currentResult()` → `OCRStudioSDKResultRef`, `registerConfig(cfg)`, `reset()`, `dispose()` |
| `OCRStudioSDKImage` | factories `createFromFile`, `createFromFileBuffer(Uint8List, pageNumber:, maxWidth:, maxHeight:)` (named args required), `createFromBase64FileBuffer`, `createFromPixelBuffer(bytes, width:, height:, rowStride:, bytesPerChannel:, format:)`, `createFromYUV({yPlane, yPlaneSize, yRowStride, yPixelStride, u..., v..., width, height})`, `createFromYUVSimple`, `createFromSystemDecoderFile(path)` (mobile OS decoder: HEIC + EXIF orientation); `rotateByNinety`, `cropByRect`, `exportBase64Jpeg()`, `dispose()` |
| `OCRStudioSDKProcessingConfig` | `createFromBuffer(Uint8List)`, `createFromJSON(path)`, `dispose()` |
| `OCRStudioSDKResultRef` / `TargetRef` / `ItemRef` / `ItemIterator` | `serialize()`, `targetsCount`, `allTargetsFinal`, `targetByIndex`, `item`, `itemsBegin/End`, `isEqual`, `step` |
| `OCRStudioSDKException` | thrown for native errors (`message`) |

Rules from the plugin docs: everything created via `create*` must be `dispose()`d; result/target/item refs are borrowed
and invalid after the next processing call or `session.dispose()`; `allTargetsFinal` is also true for an empty result -
check `targetsCount > 0`. No delegate: guidance comes from `instruction_code` in the target description.

## Architecture: worker isolate (follow the example)

All calls are synchronous and block the calling isolate. The example's pattern is the one to reuse:
- `example/lib/engine_worker.dart`: a long-lived **worker isolate** that is the sole owner of native objects
  (instance, processing config, current session). Commands: init, createSession, processImage, processFrame,
  processData, closeSession, dispose.
- `example/lib/engine.dart`: UI-side facade returning `Future`s; reads assets in the root isolate (`rootBundle`) and
  sends bytes as `TransferableTypedData`; results cross the boundary as `Serialize()` JSON parsed into plain DTOs
  (`example/lib/dto/ocr_result.dart`).
- Camera (`camera` package): Android frames as YUV420 planes with strides → `createFromYUV`; iOS frames as BGRA →
  `createFromPixelBuffer(format: COCRStudioSDKPixelFormat_BGRA)`; rotate by sensor orientation (skip when 0 - it is not
  a no-op), crop (`cropByRect`) only for Industrial OCR targets scanned through a region of interest; drop frames while
  the worker is busy.
- Gallery/photo: pass the file path; on mobile use `createFromSystemDecoderFile` (handles HEIC/EXIF).

## Example flags (`example/lib/screen/main_screen.dart`, `example/config/dev.env`)

`_oneShotKycEnabled` / `_twoSidedEnabled` are compile-time constants (`bool.fromEnvironment('ONE_SHOT_KYC')`,
`'TWO_SIDES_ENABLED'`), set with `flutter run --dart-define-from-file=config/dev.env`. The fraud-attempt checkbox adds
`fraudAttemptEnabled` + `currentDate` options. `dev.env` also has `ACT_URL`/`API_KEY` placeholders for session
activation - `--dart-define` values are compiled into the app, so keep real keys on the customer's backend (`security.md`).
Signature: `_signature` in `engine_worker.dart` - replace the placeholder (which is not valid Dart as shipped) with the
customer's `SignatureProvider`.

## Regenerating bindings

After replacing the C headers with a newer SDK: `dart run ffigen --config ffigen.yaml` (regenerates
`lib/ffi/ocr_bindings_generated.dart`), then fix any changed signatures in the wrapper classes.
