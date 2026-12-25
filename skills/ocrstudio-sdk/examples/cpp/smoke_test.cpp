// OCR Studio SDK smoke test (C++).
// Usage: OCRSTUDIO_SIGNATURE=... smoke_test <config.ocr> <image> [target_mask] [session_type]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>

#include <ocrstudiosdk/ocr_studio_exception.h>
#include <ocrstudiosdk/ocr_studio_instance.h>
#include <ocrstudiosdk/ocr_studio_result.h>

static std::string JsonEscape(const std::string& s) {
  std::string out;
  for (char c : s) {
    if (c == '"' || c == '\\') out += '\\';
    out += c;
  }
  return out;
}

int main(int argc, char** argv) {
  if (argc < 3) {
    std::fprintf(stderr, "Usage: %s <config.ocr> <image> [target_mask=*] [session_type=document_recognition]\n", argv[0]);
    return 1;
  }
  const char* signature = std::getenv("OCRSTUDIO_SIGNATURE");
  if (!signature || !*signature) {
    std::fprintf(stderr, "Set OCRSTUDIO_SIGNATURE (value from the delivery's doc/README.md)\n");
    return 1;
  }
  const bool show_values = std::getenv("OCRSTUDIO_SHOW_VALUES") && std::strcmp(std::getenv("OCRSTUDIO_SHOW_VALUES"), "1") == 0;
  const std::string config = argv[1], image_path = argv[2];
  const std::string mask = argc > 3 ? argv[3] : "*";
  const std::string session_type = argc > 4 ? argv[4] : "document_recognition";

  try {
    std::printf("LibraryVersion: %s\n", ocrstudio::OCRStudioSDKInstance::LibraryVersion());

    std::unique_ptr<ocrstudio::OCRStudioSDKInstance> instance(
        ocrstudio::OCRStudioSDKInstance::CreateFromPath(config.c_str()));
    std::printf("Engine description:\n%s\n", instance->Description());

    const std::string params = "{\"session_type\": \"" + JsonEscape(session_type) + "\", "
                               "\"target_group_type\": \"default\", "
                               "\"target_masks\": [\"" + JsonEscape(mask) + "\"]}";
    std::unique_ptr<ocrstudio::OCRStudioSDKSession> session(
        instance->CreateSession(signature, params.c_str()));
    std::printf("Session created: %s\n", session->Description());

    // Session activation - required by most deliveries. Uncomment and implement RequestActivation(), which sends the
    // unlock request to the activation server through the customer's backend and returns the reply message.
    // if (session->IsLocked()) {
    //   const ocrstudio::OCRStudioSDKString unlock_request = session->UnlockRequest();
    //   const std::string unlock_response = RequestActivation(unlock_request.CStr());
    //   session->Unlock(unlock_response.c_str());
    // }

    std::unique_ptr<ocrstudio::OCRStudioSDKImage> image(
        ocrstudio::OCRStudioSDKImage::CreateFromFile(image_path.c_str(), 0, 25000, 25000));
    session->ProcessImage(*image);

    const ocrstudio::OCRStudioSDKResult& result = session->CurrentResult();
    const int n = result.TargetsCount();
    std::printf("Targets: %d, all final: %s\n", n, result.AllTargetsFinal() ? "true" : "false");
    for (int i = 0; i < n; ++i) {
      const ocrstudio::OCRStudioSDKTarget& target = result.TargetByIndex(i);
      std::printf("Target %d: %s\n", i, target.Description());
      for (auto it = target.ItemsBegin("string"); it != target.ItemsEnd("string"); it.Step()) {
        const ocrstudio::OCRStudioSDKItem& item = it.Item();
        const std::string value = item.Value();
        std::printf("  %-32s accepted=%-5s %s\n", item.Name(), item.Accepted() ? "true" : "false",
                    show_values ? value.c_str() : ("<" + std::to_string(value.size()) + " bytes>").c_str());
      }
    }
    return n > 0 ? 0 : 3;
  } catch (const ocrstudio::OCRStudioSDKException& e) {
    std::fprintf(stderr, "OCRStudioSDKException [%s]: %s\n", e.Type(), e.Message());
    return 1;
  }
}
