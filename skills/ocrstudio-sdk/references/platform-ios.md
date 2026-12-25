# iOS (Swift / Objective-C)

Package: `OCRStudioSDK-iOS`. Swift package at `OCRStudio/` (`Package.swift` - check it for the swift-tools,
minimum iOS and C++ language versions):
- `OCRStudioCore` - Obj-C++ wrapper of the C++ API. Classes `OBJCOCRStudioSDKInstance`, `OBJCOCRStudioSDKSession`,
  `OBJCOCRStudioSDKImage`/`ImageRef`, `OBJCOCRStudioSDKResult`/`ResultRef`, `TargetRef`, `ItemRef`, `ItemIterator`,
  `OBJCOCRStudioSDKProcessingConfig`, protocol `OBJCOCRStudioSDKDelegate` (`callbackWithMessage:`).
- `OCRStudioKit` - optional ready-made layer: `OCRStudioSDKInstance` (engine + video session management),
  `OCRStudioSDKViewController` (camera UI with quads, ROI, torch, capture button, liveness mask), camera helpers.
- `ocrstudiosdk.xcframework` - static library (`ios-arm64`, `ios-arm64_x86_64-simulator`).
Sample app: `Samples/Swift` (UIKit, NFC via NFCPassportReader; deployment target and library version: see the sample project).

## Add to an app

1. Copy `OCRStudio/` into the repository (e.g. `Vendor/OCRStudio`) and add it as a **local Swift package**
   (Xcode → Add Package Dependencies → Add Local; or `.package(path: "Vendor/OCRStudio")`). Link `OCRStudioKit` (UI +
   high-level) or only `OCRStudioCore` (custom UI).
2. Add the config as a folder reference named `config` containing exactly one `*.ocr` (the sample looks it up with
   `Bundle.main.paths(forResourcesOfType: "ocr", inDirectory: "config")`).
3. Optional two-sided config: add `KYC_config.json` to the bundle - `OCRStudioKit.OCRStudioSDKInstance` loads it by that
   name and enables "two sides" availability automatically.
4. Info.plist: `NSCameraUsageDescription`, `NSPhotoLibraryUsageDescription` (gallery), and for NFC: `NFCReaderUsageDescription`,
   `com.apple.developer.nfc.readersession.iso7816.select-identifiers` (`A0000002471001`, `A0000002472001`,
   `00000000000000`) + capability "Near Field Communication Tag Reading" (entitlement `com.apple.developer.nfc.readersession.formats` = `TAG`).
5. Swift imports: `import OCRStudioKit` / `import OCRStudioCore` (module maps are provided).

CocoaPods-based apps: see how the React Native podspec vendors the same sources (`platform-react-native.md`).

## High-level path (OCRStudioKit)

```swift
let engine = OCRStudioSDKInstance(signature: SignatureProvider.value)    // never a literal in shipped code
engine.setInitializationDelegate(self)                                   // OCRStudioSDKInitialized() callback
engineQueue.async { engine.initializeEngine(configPath) }                // background queue: big config

let ocr = OCRStudioSDKViewController(lockedOrientation: false, withTorch: false, withBestDevice: true)
ocr.attachEngineInstance(engine)                                         // after initialization
ocr.ocrDelegate = self                                                   // OCRStudioSDKViewControllerDelegate
let params = ocr.sessionParams()
params.setSessionType("video_recognition")
params.setTargetGroupType("default")
params.setTargetMasks(["deu.*"])
params.setOptionWithName("sessionTimeout", to: "5.0")
params.setWithTwoSides(false)
present(ocr, animated: true)
// delegate: ocrViewControllerDidRecognize(_:fromBuffer:), ...DidRecognizeSingleImage, ...DidCompareFaces,
//           ...DidCancel, ...DidStop
```
Still images without UI: `engine.processSingleImageAsync(uiImage) { result in ... }`; face matching:
`compareFacesAsyncFromPhoto(_:andSelfie:withCompletionHandler:)`; NFC data: `engine.processData(json)`. Prefer the async
variants (the synchronous ones are marked legacy).

## Low-level path (OCRStudioCore)

```swift
let instance = OBJCOCRStudioSDKInstance(fromPath: configPath, withJsonInstanceInitParams: "{}")
let session  = instance.createSession(signature, withJsonSessionParams: json, withDelegate: feedback)
let image    = OBJCOCRStudioSDKImage(fromFile: path, withPageNumber: 0, withMaxWidth: 25000, withMaxHeight: 25000)
session.processImage(image.getRef())
let result   = session.currentResult()        // OBJCOCRStudioSDKResultRef, borrowed
let json     = result.serialize()
```
Check the exact Swift spellings Xcode generates from the Obj-C selectors (e.g. `initFromPath:withJsonInstanceInitParams:`
→ `init(fromPath:withJsonInstanceInitParams:)`). Images from the camera: `initFromSampleBuffer:` (Kit uses 32BGRA),
`initFromUIImage:`, `initFromPixelBuffer:...`; rotate with `rotateByNinety:` according to device orientation.

## Notes

- Engine init and processing must stay off the main thread; deliver results to the UI on the main queue.
- Keep the session alive after the scan if NFC verification follows (same session for `processData`).
- The Kit's `OCRStudioSDKInstance` keeps one current video session; for concurrent flows use `OCRStudioCore` directly.
- Simulator slice exists, but camera flows need a device; NFC needs iPhone 7+ and the minimum iOS version of the NFC library.
- App Store: Xcode picks the device slice of the xcframework automatically. Review the app's `PrivacyInfo.xcprivacy`
  (the Flutter plugin and RN example ship one) for the data the app collects (photos, identity documents, face data).
