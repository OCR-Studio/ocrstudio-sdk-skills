# C++ (Linux, Windows, macOS)

Headers: `include/ocrstudiosdk/*.h`. Library: `libocrstudiosdk.so` / `ocrstudiosdk.dll` + `lib/ocrstudiosdk.lib` /
`libocrstudiosdk.dylib`. C++11 or later. Exceptions: `ocrstudio::OCRStudioSDKException` (not derived from
`std::exception` - catch it explicitly).

## Build

CMake (recommended for customer projects):

```cmake
set(OCRSTUDIO_SDK_DIR "" CACHE PATH "Path to OCRStudioSDK-<Platform>")
add_library(ocrstudiosdk SHARED IMPORTED)
if(WIN32)
  set_target_properties(ocrstudiosdk PROPERTIES
    IMPORTED_LOCATION "${OCRSTUDIO_SDK_DIR}/bin/ocrstudiosdk.dll"
    IMPORTED_IMPLIB   "${OCRSTUDIO_SDK_DIR}/lib/ocrstudiosdk.lib")
elseif(APPLE)
  set_target_properties(ocrstudiosdk PROPERTIES IMPORTED_LOCATION "${OCRSTUDIO_SDK_DIR}/bin/libocrstudiosdk.dylib")
else()
  set_target_properties(ocrstudiosdk PROPERTIES IMPORTED_LOCATION "${OCRSTUDIO_SDK_DIR}/bin/libocrstudiosdk.so")
endif()
target_include_directories(ocrstudiosdk INTERFACE "${OCRSTUDIO_SDK_DIR}/include")

target_link_libraries(my_app PRIVATE ocrstudiosdk)
set_target_properties(my_app PROPERTIES BUILD_RPATH "${OCRSTUDIO_SDK_DIR}/bin" INSTALL_RPATH "$ORIGIN/../lib")
```
On Windows copy `ocrstudiosdk.dll` next to the executable (post-build step). Plain command lines are in the package
samples (`build_ocrstudiosdk_sample.sh`, `.vcxproj`).

## Adapter skeleton

```cpp
#include <ocrstudiosdk/ocr_studio_instance.h>
#include <ocrstudiosdk/ocr_studio_exception.h>
#include <ocrstudiosdk/ocr_studio_result.h>
#include <memory>
#include <string>
#include <map>

struct Field { std::string value; bool accepted; double confidence; };
struct DocumentResult { std::string type; std::map<std::string, Field> fields; bool final_ = false; };

class DocumentRecognizer {
 public:
  DocumentRecognizer(const std::string& config_path, std::string signature)
      : signature_(std::move(signature)),
        instance_(ocrstudio::OCRStudioSDKInstance::CreateFromPath(
            config_path.c_str(),
            R"({"enable_lazy_initialization": false})")) {}

  // Thread-safe as long as every call uses its own session (created here).
  DocumentResult Recognize(const std::string& image_path, const std::string& session_json) const {
    std::unique_ptr<ocrstudio::OCRStudioSDKSession> session(
        instance_->CreateSession(signature_.c_str(), session_json.c_str()));
    // Session activation (most deliveries) - enable and implement RequestActivation():
    // if (session->IsLocked()) {
    //   const ocrstudio::OCRStudioSDKString request = session->UnlockRequest();
    //   session->Unlock(RequestActivation(request.CStr()).c_str());   // customer backend -> activation server
    // }
    std::unique_ptr<ocrstudio::OCRStudioSDKImage> image(
        ocrstudio::OCRStudioSDKImage::CreateFromFile(image_path.c_str(), 0, 25000, 25000));
    session->ProcessImage(*image);
    return Convert(session->CurrentResult());   // convert while the session is alive
  }

 private:
  static DocumentResult Convert(const ocrstudio::OCRStudioSDKResult& r) {
    DocumentResult out;
    out.final_ = r.TargetsCount() > 0 && r.AllTargetsFinal();
    if (r.TargetsCount() == 0) return out;
    const auto& t = r.TargetByIndex(0);        // iterate all targets if several documents are expected
    out.type = t.Description();                // parse JSON with your JSON library; "specific_type"
    for (auto it = t.ItemsBegin("string"); it != t.ItemsEnd("string"); it.Step()) {
      const auto& item = it.Item();
      out.fields[item.Name()] = {item.Value(), item.Accepted(), item.Confidence()};
    }
    return out;
  }

  std::string signature_;
  std::unique_ptr<ocrstudio::OCRStudioSDKInstance> instance_;
};
```
Translate `OCRStudioSDKException` (`e.Type()`, `e.Message()`) into the application's error type at the call site.

## Session activation

Most deliveries require session activation: right after `CreateSession`, if the session is locked, send `UnlockRequest()`
to the activation server through the customer's backend and pass the reply to `Unlock()` (`session-workflows.md` §10).
`RequestActivation()` is blocking here; in an async server run it on the worker thread that owns the session. Map a
failed activation to its own error, distinct from "nothing recognized".

## Delegate

```cpp
class Feedback : public ocrstudio::OCRStudioSDKDelegate {
 public:
  void Callback(const char* json_message) override { /* copy the string, post to UI/log queue */ }
};
Feedback feedback;   // must outlive the session
auto session = std::unique_ptr<ocrstudio::OCRStudioSDKSession>(
    instance->CreateSession(sig, params, &feedback));
```

## Memory notes

- Every `Create*`, `DeepCopy*`, `CreateSession` → `std::unique_ptr`.
- `CurrentResult()`, `TargetByIndex()`, `Item()`, `Item().Image()` are references into the session.
- `ExportBase64JPEG()` returns an `OCRStudioSDKString` by value; use `.CStr()` while it is alive.
- From an in-memory upload use `CreateFromFileBuffer(data, size, 0, max_w, max_h)`. `CreateFromPixelBuffer` and
  `CreateFromBuffer` copy the pixels (documented in the header); keep other input buffers alive until `ProcessImage` returns
  unless the customer's headers say otherwise.

Smoke test: `examples/cpp/`.
