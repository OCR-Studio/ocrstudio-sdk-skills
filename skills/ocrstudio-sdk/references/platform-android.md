# Android (Java / Kotlin)

Package: `OCRStudioSDK-Android`. API = Java binding (`ai.ocrstudio.sdk.*`, same as `lang-java.md`).
Reference app: `sample/` (CameraX, video + photo recognition, face matching, liveness, two-sided, NFC).
Sample toolchain (AGP, Gradle, compile/target/**min** SDK, Java): check `sample/build.gradle`,
`sample/app/build.gradle` and the Gradle wrapper of the package; the app's `minSdk` must not be lower than the sample's.

## Wiring the SDK into an app module

| From the package | Into the app module |
|---|---|
| `bindings/java/jniocrstudiosdk.jar` | `app/src/main/libs/` (or `app/libs/`) + `implementation fileTree(dir: 'src/main/libs', include: ['*.jar'])` |
| `bin/libjniocrstudiosdk.so` (armeabi-v7a) | `app/src/main/jniLibs/armeabi-v7a/` |
| `bin-64/libjniocrstudiosdk.so` (arm64-v8a) | `app/src/main/jniLibs/arm64-v8a/` |
| `bin-x86_64/libjniocrstudiosdk.so` (x86_64, emulators) | `app/src/main/jniLibs/x86_64/` |
| `config/*.ocr` | `app/src/main/assets/config/` (exactly one file) |
| two-sided processing config JSON (optional) | `app/src/main/res/raw/kyc_config.json` (sample) or assets |

- Prefer a separate Gradle library module (`:ocrstudio`) that holds jar, jniLibs and the adapter; the app depends on it.
- If the app uses `abiFilters` or App Bundles with ABI splits, make sure the shipped ABIs are included.
- The `.so` is statically linked against the C++ runtime (depends only on libc/libm/libdl), so it does not conflict with
  `libc++_shared.so` from other libraries.
- R8/ProGuard (release): keep the JNI-bound classes. The native library calls back into
  `jniocrstudiosdkJNI.SwigDirector_*` for delegates; if R8 renames them, callbacks crash. The sample enables
  `minifyEnabled` for release without keep rules - add these (recommended, not from the vendor):
  ```
  -keep class ai.ocrstudio.sdk.** { *; }
  -keepclassmembers class * extends ai.ocrstudio.sdk.OCRStudioSDKDelegate { *; }
  ```
- Large configs: the sample sets `android:largeHeap="true"`; the config is read fully into a byte array for
  `CreateFromBuffer`.

## Engine lifecycle

```kotlin
object OcrEngine {                                   // process-wide singleton
    @Volatile var instance: OCRStudioSDKInstance? = null; private set
    fun load(context: Context) = Executors.newSingleThreadExecutor().execute {
        val bytes = context.assets.open("config/" + context.assets.list("config")!!.first { it.endsWith(".ocr") })
            .use { it.readBytes() }
        System.loadLibrary("jniocrstudiosdk")
        instance = OCRStudioSDKInstance.CreateFromBuffer(bytes,
            """{"enable_lazy_initialization": true, "enable_delayed_initialization": false}""")
        // expose Loading/Ready/Error as LiveData/StateFlow
    }
}
```
Start loading in `Application.onCreate()`; gate the scan UI on "Ready".

## Camera frames (CameraX)

- `ImageAnalysis` with `OUTPUT_IMAGE_FORMAT_YUV_420_888` and `STRATEGY_KEEP_ONLY_LATEST` (drop frames while busy).
- Build the image from the three planes, passing row and pixel strides (copy each plane into `rowStride * height` bytes -
  the buffer after the last row may be shorter):
  ```java
  OCRStudioSDKImage.CreateFromYUV(yBytes, yRowStride, yPixelStride,
                                  uBytes, uRowStride, uPixelStride,
                                  vBytes, vRowStride, vPixelStride,
                                  width, height, OCRStudioSDKYUVFormat.OCRSTUDIOSDK_YUV_FORMAT_420_888);
  ```
  (YUV is ~45 ms/frame cheaper than converting to RGBA in OCR Studio's tests.)
- Rotate by `imageInfo.rotationDegrees / 90` (`RotateByNinety`, skip when 0), then `CropByRect` only for Industrial OCR
  targets scanned through a region of interest (`session-workflows.md` §11); do not crop ID document frames.
- `session.ProcessImage(frame); frame.delete();` then check `result.TargetsCount() > 0 && result.AllTargetsFinal()`;
  when both hold: `clearAnalyzer()` and stop. Always `imageProxy.close()`.
- Photo/gallery: `Bitmap` (ARGB_8888) → `copyPixelsToBuffer` → `CreateFromPixelBuffer(bytes, w, h, rowBytes, 1,
  OCRSTUDIOSDK_PIXEL_FORMAT_RGBA)`; or JPEG bytes → `CreateFromFileBuffer(bytes)`. Apply EXIF rotation yourself.

## Sessions

- Video: `session_type "video_recognition"`, options `sessionTimeout` (`"5.0"`, two-sided `"10.0"`), `output_modes
  "field_geometry"` for overlays; pass a delegate (the sample's `Session` class extends `OCRStudioSDKDelegate`) and post
  callback data to `LiveData` - the callback runs on the analysis thread.
- Create sessions on a background executor; keep the session after the scan if NFC verification follows (`ProcessData`).
- Release: `session.delete()` (the sample only calls `Reset()` and drops the reference - prefer `delete()`).

## Permissions / manifest

`CAMERA` (+ `<uses-feature android:name="android.hardware.camera"/>`), `NFC` if chip reading is used. The activity that
receives NFC intents: `launchMode="singleTop"` + foreground dispatch. Lock scan activities to portrait or handle rotation
explicitly. No network permission is needed by the SDK itself.

## NFC

JMRTD + `scuba-sc-android` (versions as in `sample/app/build.gradle`); BAC key from document number, birth date, expiry date taken from the
recognition result; read DG1 (MRZ) and DG2 (face) on a background thread; then `ProcessData` in the same session
(`session-workflows.md` §8). Sample classes: `NfcAdapterExt`, `PassportReader`, `NfcModel`, `PassportKey`.
