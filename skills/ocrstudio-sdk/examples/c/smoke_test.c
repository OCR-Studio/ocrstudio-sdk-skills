/* OCR Studio SDK smoke test (C API).
 * Usage: OCRSTUDIO_SIGNATURE=... smoke_test_c <config.ocr> <image> [target_mask] [session_type]
 * Build (Linux): gcc smoke_test.c -I$SDK/bindings/c -L$SDK/bin -lcocrstudiosdk -Wl,-rpath,$SDK/bin -o smoke_test_c
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <cocrstudiosdk/c_ocr_studio_instance.h>
#include <cocrstudiosdk/c_ocr_studio_result.h>

static char err_buf[1024];
static COCRStudioSDKErrorMessage err = { err_buf, sizeof(err_buf) };

#define CHECK(call) do { if ((call) != 0) { fprintf(stderr, "Error in %s: %s\n", #call, err.buffer); rc = 1; goto cleanup; } } while (0)

int main(int argc, char** argv) {
  COCRStudioSDKInstance instance = NULL;
  COCRStudioSDKSession session = NULL;
  COCRStudioSDKImage image = NULL;
  COCRStudioSDKImageRef image_ref = NULL;
  COCRStudioSDKResultRef result = NULL;
  int rc = 0, targets = 0, all_final = 0, i;
  const char* version = NULL;
  const char* description = NULL;
  char params[1024];
  const char* signature = getenv("OCRSTUDIO_SIGNATURE");
  const char* show = getenv("OCRSTUDIO_SHOW_VALUES");
  int show_values = show && strcmp(show, "1") == 0;

  if (argc < 3) {
    fprintf(stderr, "Usage: %s <config.ocr> <image> [target_mask=*] [session_type=document_recognition]\n", argv[0]);
    return 1;
  }
  if (!signature || !*signature) {
    fprintf(stderr, "Set OCRSTUDIO_SIGNATURE (value from the delivery's doc/README.md)\n");
    return 1;
  }
  if (strchr(argc > 3 ? argv[3] : "", '"') || strchr(argc > 4 ? argv[4] : "", '"')) {
    fprintf(stderr, "Quotes are not allowed in mask/session type\n");
    return 1;
  }
  snprintf(params, sizeof(params),
           "{\"session_type\": \"%s\", \"target_group_type\": \"default\", \"target_masks\": [\"%s\"]}",
           argc > 4 ? argv[4] : "document_recognition", argc > 3 ? argv[3] : "*");

  CHECK(COCRStudioSDKInstanceLibraryVersion(&version, &err));
  printf("LibraryVersion: %s\n", version);

  CHECK(COCRStudioSDKInstanceCreateFromPath(&instance, argv[1], NULL, &err));
  CHECK(COCRStudioSDKInstanceDescription(&instance, &description, &err));   /* note: pointer to the handle */
  printf("Engine description:\n%s\n", description);

  CHECK(COCRStudioSDKInstanceCreateSession(&instance, &session, signature, params, &err));

  /* Session activation - required by most deliveries. Uncomment and implement request_activation(), which sends the
   * unlock request to the activation server through the customer's backend and writes the reply message to `response`.
   * {
   *   int locked = 0;
   *   CHECK(COCRStudioSDKSessionIsLocked(session, &locked, &err));
   *   if (locked) {
   *     COCRStudioSDKString unlock_request;
   *     const char* request_str = NULL;
   *     char response[4096];
   *     CHECK(COCRStudioSDKSessionUnlockRequest(session, &unlock_request, &err));
   *     CHECK(COCRStudioSDKStringCStr(&unlock_request, &request_str, &err));
   *     int activated = request_activation(request_str, response, sizeof(response));
   *     COCRStudioSDKStringDestroy(&unlock_request, &err);
   *     if (!activated) { fprintf(stderr, "Session activation failed\n"); rc = 1; goto cleanup; }
   *     CHECK(COCRStudioSDKSessionUnlock(session, response, &err));
   *   }
   * }
   */

  CHECK(COCRStudioSDKImageCreateFromFile(&image, argv[2], 0, 25000, 25000, &err));
  CHECK(COCRStudioSDKImageGetRef(&image, &image_ref, &err));
  CHECK(COCRStudioSDKSessionProcessImage(session, image_ref, &err));
  CHECK(COCRStudioSDKSessionCurrentResult(session, &result, &err));        /* borrowed */
  CHECK(COCRStudioSDKResultTargetsCount(result, &targets, &err));
  CHECK(COCRStudioSDKResultAllTargetsFinal(result, &all_final, &err));
  printf("Targets: %d, all final: %s\n", targets, all_final ? "true" : "false");

  for (i = 0; i < targets; ++i) {
    COCRStudioSDKTargetRef target = NULL;
    COCRStudioSDKItemIterator it = NULL, end = NULL;
    const char* target_desc = NULL;
    CHECK(COCRStudioSDKResultTargetByIndex(result, i, &target, &err));
    CHECK(COCRStudioSDKTargetDescription(target, &target_desc, &err));
    printf("Target %d: %s\n", i, target_desc);
    if (COCRStudioSDKTargetItemsBegin(target, &it, "string", &err) != 0 ||
        COCRStudioSDKTargetItemsEnd(target, &end, "string", &err) != 0) {
      fprintf(stderr, "Error: %s\n", err.buffer);
      rc = 1;
    } else {
      for (;;) {
        int equal = 0, accepted = 0;
        COCRStudioSDKItemRef item = NULL;
        const char* name = NULL;
        const char* value = NULL;
        if (COCRStudioSDKItemIteratorIsEqual(it, end, &equal, &err) != 0) { rc = 1; break; }
        if (equal) break;
        if (COCRStudioSDKItemIteratorItem(it, &item, &err) != 0 ||
            COCRStudioSDKItemName(item, &name, &err) != 0 ||
            COCRStudioSDKItemValue(item, &value, &err) != 0 ||
            COCRStudioSDKItemAccepted(item, &accepted, &err) != 0) { rc = 1; break; }
        if (show_values) printf("  %-32s accepted=%-5s %s\n", name, accepted ? "true" : "false", value);
        else printf("  %-32s accepted=%-5s <%u bytes>\n", name, accepted ? "true" : "false", (unsigned)strlen(value));
        if (COCRStudioSDKItemIteratorStep(it, &err) != 0) { rc = 1; break; }
      }
    }
    if (it) COCRStudioSDKItemIteratorDestroy(&it, &err);      /* iterators are owned */
    if (end) COCRStudioSDKItemIteratorDestroy(&end, &err);
    if (rc) goto cleanup;
  }
  rc = targets > 0 ? 0 : 3;

cleanup:
  if (image) COCRStudioSDKImageDestroy(&image, &err);
  if (session) COCRStudioSDKSessionDestroy(&session, &err);
  if (instance) COCRStudioSDKInstanceDestroy(&instance, &err);
  return rc;
}
