# Session workflows

Recipes per use case. Code is C++-flavoured pseudocode; map names with `api-core.md` §11 and the
language reference. Every session type must be present in `Instance.Description().session_types`.

## Contents
1. Single image / upload (`document_recognition`)
2. Multi-page files and several documents in one image
3. Video stream / camera (`video_recognition`)
4. Two-sided documents (`video_recognition` + processing config)
5. Face matching (`face_matching`)
6. Liveness (`liveness_detection`)
7. KYC (`kyc_process`) and one-shot KYC
8. RFID / NFC chip verification (`ProcessData`)
9. Fraud and image-analysis checks
10. Session lock / dynamic activation
11. Industrial OCR

## 1. Single image / upload

```
params = {session_type:"document_recognition", target_group_type:"default",
          target_masks:[...], output_modes:["field_geometry"], options:{}}
session = instance.CreateSession(signature, json(params))
image   = Image.CreateFromFileBuffer(bytes, len, 0, 25000, 25000)   // or CreateFromFile / CreateFromBase64FileBuffer
session.ProcessImage(image)
out     = convert(session.CurrentResult())                        // convert BEFORE releasing
release image, session
```
- One `ProcessImage` is enough for a still image; the result is complete after the call.
- For a server API: decode/validate the upload size first, and run the call in a worker
  pool (it is CPU-bound and synchronous).
- Add `"extractTemplateImages":"true"` if the app needs the rectified document page image.

## 2. Multi-page files and several documents

- Multi-page TIFF inputs: `Image.PagesCount(path)` then `CreateFromFile(path, page)` for each page; process each
  page in the same session if the pages belong to one document, or separate sessions otherwise.
- A single image may yield several targets (e.g. in the "Many ID" scenario): always iterate `TargetsCount()`,
  never assume index 0 unless the session type is `face_matching`/`liveness_detection`.

## 3. Video stream / camera

```
params.session_type = "video_recognition"
params.options.sessionTimeout = "5.0"        // seconds; "0" disables the timeout
session = instance.CreateSession(signature, json(params), delegate)   // delegate optional (guidance)
for each frame (drop frames while busy):
    img = Image.CreateFromYUV(...) | CreateFromPixelBuffer(...)
    if rotation != 0: img.RotateByNinety(rotation/90)   // make the document upright
    img.CropByRect(roi)                                 // only for Industrial OCR targets (see §11)
    session.ProcessImage(img); release img
    r = session.CurrentResult()
    update UI from r (quads via field_geometry, delegate messages, instruction_code)
    if r.TargetsCount() > 0 && r.AllTargetsFinal(): stop camera, convert r, break
on timeout the result becomes final with whatever was accumulated
```
- Results accumulate across frames; the engine decides when a target is final.
- Keep the session until you have converted the result (and finished RFID verification, if any): the samples deliberately do
  not `Reset()` after a scan because `ProcessData` needs the same session.
- Camera specifics: Android `platform-android.md`, iOS `platform-ios.md`, Flutter `platform-flutter.md`.

## 4. Two-sided documents

The engine asks for the other side when the first one is recognized with enough confidence.

1. `session_type: "video_recognition"`, a longer `sessionTimeout` (samples: `"10.0"`).
2. Create the processing config and register it right after creating the session:
   ```
   cfg = ProcessingConfig.CreateFromJSON(path) | CreateFromBuffer(bytes, len)
   session.RegisterConfig(cfg)        // keep cfg alive while the session lives
   ```
3. Processing config JSON (the delivered samples call it `kyc_config.json` / `KYC_config.json`):
   ```json
   {
     "target_document": ["anydrvlic", "anyid", "anyrp"],
     "required_pages": ["front", "back"],
     "page_limit": [0.45, 0.55],
     "messages": {
       "wrong_document": "Please show ...",
       "need_next_page": { "front": "Flip the document and show the front side",
                           "back":  "Flip the document and show the back side" },
       "wait": "Hold steady",
       "done": "Recognition Complete"
     }
   }
   ```
   - `target_document`: predefined groups (`anydrvlic`, `anyid`, `anyrp`, `anypassport`) or masks like `"are.id.*"`.
   - `required_pages`: pages that must be shown.
   - `page_limit`: split of the session timeout between sides (first side 45 %, second 55 % recommended to allow flipping).
   - `messages`: the strings delivered back as guidance; localize them here.
4. Show guidance from the delegate messages (`common`/`instruction`) or, where there is no delegate, from the
   target's `instruction_code`.

## 5. Face matching

```
session = instance.CreateSession(signature, {"session_type":"face_matching","target_group_type":"default"})
session.ProcessImage(faceA); session.ProcessImage(faceB)
r = session.CurrentResult()
if r.TargetsCount() == 0: fail("no face matching result")      // e.g. no face found
t = r.TargetByIndex(0)
if t.HasItem("string","similarity_estimation"): score = t.Item("string","similarity_estimation").Value()
else: status = t.Item("string","face_similarity_status").Value() if present   // error reason
```
- Exactly two images per session. A typical source for A is the document photo (`image` item of the document result,
  or the RFID chip photo) and for B a selfie.
- The score is returned as a string; parse it and apply the customer's threshold (ask the user; do not invent one).

## 6. Liveness

```
session = instance.CreateSession(signature, {"session_type":"liveness_detection","target_group_type":"default",
                                              "output_modes":"field_geometry"})
for each front-camera frame: ProcessImage(frame);
    r = CurrentResult()
    if r.TargetsCount() == 0: continue                  // nothing detected yet
    code = json(r.TargetByIndex(0).Description()).instruction_code
    show instruction for code; stop when r.AllTargetsFinal()
```
Instruction codes used by the samples: `Straight`, `Left`, `Right`, `Up`, `Down` (turn head), `HoldStill`,
`CT` (complete); `none`/empty = no hint. Mirror the preview for the user but pass frames as captured, rotated upright.

## 7. KYC

- `kyc_process` (only if listed in the config): document recognition, followed by face verification and
  liveness in one session. The delegate sends `instruction` messages; `provide_selfie_photo` means the app must now
  capture a selfie and pass it with `ProcessImage`. Delivered samples do not include a full `kyc_process` example -
  confirm the exact step sequence with OCR Studio before building production UI on it.
- One-shot KYC: `"oneShotKYCEnabled":"true"` in a `document_recognition` session compares the document photo with the
  presenter's face in the **same** image. Only configs that support it (sample notes: the `many_id` config).

## 8. RFID / NFC chip verification

Reading the chip is done by the app with a third-party library; the SDK compares the chip data with the recognized
document.
- Android sample: JMRTD (`org.jmrtd:jmrtd`, `net.sf.scuba:scuba-sc-android`), activity `launchMode="singleTop"`,
  NFC foreground dispatch, read in a background thread using the BAC key built from document number, birth date and
  expiry date from the recognition result.
- iOS sample: NFCPassportReader (https://github.com/AndyQ/NFCPassportReader, SPM; minimum iOS as
  required by that library). Add the Near Field
  Communication Tag Reading capability, `NFCReaderUsageDescription`, and
  `com.apple.developer.nfc.readersession.iso7816.select-identifiers` = `A0000002471001`, `A0000002472001`, `00000000000000`.
- Flutter sample: `flutter_nfc_kit` + `dmrtd`.

Then, **in the same session** that recognized the document:

```
doc_type = json(target.Description()).specific_type
data = {"doc_type": doc_type,
        "physical_fields": {
          "rfid_mrz":   {"value": "<MRZ from chip DG1, newlines removed>", "type": "String"},
          "rfid_photo": {"value": "<base64 JPEG from chip DG2>", "type": "Image"}}}
session.ProcessData(json(data))
r = session.CurrentResult()                       // re-read the result after ProcessData
if r.TargetsCount() == 0: fail("no document target in the session")
t = r.TargetByIndex(0)
check = t.Item("fraud_attempt", "fraud_attempt_rfid").Value()   // "not_detected" | "detected" | "undefined"
```
- `not_detected`: chip data matches the document; `detected`: mismatch (possible fraud); `undefined`: data missing/unreadable.
- `target.Description()` contains `specific_type_has_rfid` (1 if the document type has a chip) - use it to decide whether to offer NFC.

## 9. Fraud and image-analysis checks

- `"fraudAttemptEnabled":"true"` (plus `"currentDate":"dd.MM.yyyy"` as the mobile samples do) adds items of type
  `fraud_attempt` (names seen: `fraud_attempt_rfid`, `fraud_attempt_data`, `fraud_attempt_face`).
- `"imageAnalysisEnabled":"true"` detects edited document images.
- Both must be part of the customer's license/config. Treat values other than `not_detected` as "needs review", not as
  definitive fraud, unless the customer's policy says otherwise.

## 10. Session lock / dynamic activation

Most deliveries require session activation: a session is locked after creation and has to be unlocked before it can
process images.

```
if session.IsLocked():
    request  = session.UnlockRequest().CStr()          // unique message
    response = customer_activation_backend(request)   // e.g. POST {"action":"activate_id_session","message":request}
    session.Unlock(response)
```
The samples contain this flow commented out, posting to an activation URL with an `X-API-Key` header and reading
`message` from the JSON reply. The activation endpoint and key come from OCR Studio/the customer - ask; never hard-code
keys in the app. `Session.Description()` also reports `"locked"`.

## 11. Industrial OCR

Configs may include "industrial" targets (VIN, meters, container seals, shipping containers, license plates).
Use the target group/masks from `Description()`.
Industrial OCR targets are usually scanned by displaying a region of interest (ROI) and cropping the input image to that
ROI with `CropByRect` - this is what `CropByRect` is intended for. Do not crop ID document images.
