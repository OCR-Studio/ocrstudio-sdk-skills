# Reading results

Field names, item types and attributes depend on the config and target type. Read them from the result at runtime;
do not hard-code assumptions about which fields every document has. The shapes below are taken from the SDK
headers and the official samples.

## Object tree

```
Result                      (borrowed from the session)
  TargetsCount(), TargetByIndex(i), AllTargetsFinal(), Serialize(), DeepCopy()
  Target                    one document / face
    Description()           JSON, see below
    IsFinal()
    ItemsCountByType(type), HasItem(type, name), Item(type, name)
    ItemsBegin(type) .. ItemsEnd(type)   map-like iteration, Key() == item name
    Item
      Type(), Name(), Value() (string), Confidence() (0..1), Accepted() (bool)
      Attributes()          JSON map of string → string
      HasImage(), Image()   borrowed image
      Description()         JSON with everything above + geometry
```

Iteration (C++; other bindings use `IsEqualTo`/`Step`):

```cpp
for (auto it = target.ItemsBegin("string"); it != target.ItemsEnd("string"); it.Step()) {
  const auto& item = it.Item();
  // item.Name(), item.Value(), item.Accepted(), item.Confidence()
}
```

## Item types

| Type | Content |
|---|---|
| `string` | Text fields: name, surname, document number, dates, MRZ lines, ... For `face_matching`: `similarity_estimation` or `face_similarity_status`. |
| `image` | Image fields: photo, signature, and document pages when `extractTemplateImages` is on. Use `Item.Image()`. |
| `fraud_attempt` | Check results when fraud/RFID checks are enabled: `fraud_attempt_rfid`, `fraud_attempt_data`, `fraud_attempt_face`; values `not_detected` / `detected` / `undefined`. |
| others | e.g. `page`, `template` - listed in `target.Description().item_types`. |

Always loop over `item_types` from the target description when you need "everything".

## Target description

```json
{
  "target_type": "...",                    // general kind (document, face, ...)
  "specific_type": "deu.id.type1",         // concrete document type, use it for ProcessData's doc_type
  "specific_type_display_name": "...",     // may be absent
  "specific_type_has_rfid": 1,             // 1 if the document type has a chip
  "instruction_code": "Left",              // liveness/two-sided guidance; "none"/"" = no hint
  "item_types": ["string", "image", "fraud_attempt"],
  "attributes": { "...": "..." }
}
```

## Item description

```json
{
  "name": "surname",
  "value": "MUSTERMANN",
  "accepted": true,
  "attributes": { "...": "..." },
  "field_geometry": { "quad": [[x1,y1],[x2,y2],[x3,y3],[x4,y4]], "line_quads": [ [[x,y],...], ... ] }
}
```
`field_geometry` is present only with `output_modes: ["field_geometry"]`; character alternatives only with
`"character_alternatives"`. Coordinates are pixels in the image passed to `ProcessImage` (after your rotation/crop):
add the crop offset back and scale to the preview to draw overlays.

## Serialize()

`Result.Serialize()` returns the whole result as one JSON string - the easiest way to move results across process,
isolate or bridge boundaries (Flutter worker isolates, React Native, microservices):

```json
{
  "isAllTargetsFinal": true,
  "targets": [
    {
      "description": { ...target description... },
      "isFinal": true,
      "items": {
        "string": { "surname": { "value": "...", "accepted": true, ... }, ... },
        "image":  { "photo":   { "image_base64": "...", ... }, ... },
        "fraud_attempt": { ... }
      }
    }
  ]
}
```
Serialized results include base64 images and **personal data**: they can be large and are sensitive.

## Converting to the app's model

- Map to a typed DTO in the adapter: `DocumentResult { type, fields: {name → {value, accepted, confidence}}, images, checks }`.
- `accepted == false` means the engine is not confident in the field. Surface it (e.g. "needs manual review") instead of
  silently using the value.
- Dates and other values are strings as printed on the document; normalize in the adapter if the app needs typed values,
  and keep the raw value.
- Export images with `Image.ExportBase64JPEG()` (returns `OCRStudioSDKString` in C++/Java/Python/Node - call `CStr()`;
  Obj-C/Dart return a native string) or `ExportPixelBuffer`.
- Convert before the next `ProcessImage`, `Reset()` or session release, or `DeepCopy()` the result/target.
