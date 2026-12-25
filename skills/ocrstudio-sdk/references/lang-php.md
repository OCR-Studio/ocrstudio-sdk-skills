# PHP (Linux)

No prebuilt extension: build it from the SDK package with the exact PHP version used in production.

```bash
cd samples/ocrstudiosdk_sample_php
bash build_php_wrapper.sh ../../bin "$(which php-config)"    # needs php-dev (php-config, headers), cmake, g++
php -c php.ini ocrstudiosdk_sample_php.php <image> <config.ocr> <mask>
```
The script builds SWIG from the bundled tarball and produces the `phpocrstudiosdk` extension in `../../bin`;
`php.ini` in the sample shows how to load it (`extension_dir`, `extension=phpocrstudiosdk`). In production add the
extension to the PHP-FPM/CLI ini (`/etc/php/<ver>/mods-available/`) and make `libocrstudiosdk.so` resolvable (ldconfig).

API (classes are global, PascalCase methods like C++):

```php
$instance = OCRStudioSDKInstance::CreateFromPath($configPath);
$session  = $instance->CreateSession($signature, json_encode($params));
// Session activation (most deliveries) - enable and implement request_activation():
// if ($session->IsLocked()) {
//     $session->Unlock(request_activation($session->UnlockRequest()->CStr()));   // customer backend -> activation server
// }
$image    = OCRStudioSDKImage::CreateFromFile($path);          // byte buffers: use CreateFromBase64FileBuffer(base64_encode($bytes))
$session->ProcessImage($image);
$result   = json_decode($session->CurrentResult()->Serialize()->CStr(), true);
```
- **Session activation** (most deliveries): right after `CreateSession`, if the session is locked, send `UnlockRequest()`
  to the activation server through the customer's backend and pass the reply to `Unlock()` (`session-workflows.md` §10).
- Errors arrive as `Exception` with `"CRITICAL!: <Type> exception caught: <Message>"`.
- Creating an instance per request is very expensive, and classic PHP-FPM/mod_php does not keep objects between
  requests. Use a long-running PHP process that creates the instance once (queue worker via CLI, RoadRunner, Swoole,
  FrankenPHP worker mode), or put recognition behind an internal service (C++/Python/Java) and call it from PHP.
- Verify each API call against the generated `ocrstudiosdk.php`/extension.
