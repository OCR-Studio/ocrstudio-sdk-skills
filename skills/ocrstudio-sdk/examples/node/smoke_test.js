// OCR Studio SDK smoke test (Node.js addon - shipped in the Windows and macOS packages).
// Usage: OCRSTUDIO_SIGNATURE=... OCRSTUDIO_NODE_ADDON=<sdk>/bin/nodeocrstudiosdk.node \
//        node smoke_test.js <config.ocr> <image> [mask] [session_type]
'use strict';
const path = require('path');

function main() {
  const [config, image, mask = '*', sessionType = 'document_recognition'] = process.argv.slice(2);
  if (!config || !image) {
    console.error('Usage: node smoke_test.js <config.ocr> <image> [target_mask=*] [session_type=document_recognition]');
    return 1;
  }
  const signature = process.env.OCRSTUDIO_SIGNATURE;
  if (!signature) {
    console.error("Set OCRSTUDIO_SIGNATURE (value from the delivery's doc/README.md)");
    return 1;
  }
  const addonPath = process.env.OCRSTUDIO_NODE_ADDON;
  if (!addonPath) {
    console.error('Set OCRSTUDIO_NODE_ADDON to the absolute path of nodeocrstudiosdk.node');
    return 1;
  }
  const showValues = process.env.OCRSTUDIO_SHOW_VALUES === '1';
  const sdk = require(path.resolve(addonPath));

  try {
    console.log('LibraryVersion:', sdk.OCRStudioSDKInstance.LibraryVersion());
    const instance = sdk.OCRStudioSDKInstance.CreateFromPath(path.resolve(config), JSON.stringify({}));
    let types;
    try { types = JSON.parse(instance.Description()).session_types; } catch (_) { types = instance.Description(); }
    console.log('Session types:', types);

    const session = instance.CreateSession(signature, JSON.stringify({
      session_type: sessionType, target_group_type: 'default', target_masks: [mask],
    }));

    // Session activation - required by most deliveries. Uncomment and implement requestActivation(), which sends the
    // unlock request to the activation server through the customer's backend and resolves to the reply message
    // (make main() async and replace the last line with `main().then((code) => { process.exitCode = code; });`).
    // if (session.IsLocked()) {
    //   const unlockRequest = session.UnlockRequest().CStr();
    //   session.Unlock(await requestActivation(unlockRequest));
    // }

    const img = sdk.OCRStudioSDKImage.CreateFromFile(path.resolve(image));
    session.ProcessImage(img);

    const result = session.CurrentResult();
    const n = result.TargetsCount();
    console.log(`Targets: ${n}, all final: ${result.AllTargetsFinal()}`);
    for (let i = 0; i < n; ++i) {
      const target = result.TargetByIndex(i);
      console.log(`Target ${i}: ${target.Description()}`);
      for (let it = target.ItemsBegin('string'); !it.IsEqualTo(target.ItemsEnd('string')); it.Step()) {
        const item = it.Item();
        const value = showValues ? item.Value() : `<${item.Value().length} chars>`;
        console.log(`  ${item.Name().padEnd(32)} accepted=${String(item.Accepted()).padEnd(5)} ${value}`);
      }
    }
    session.Reset();
    return n > 0 ? 0 : 3;
  } catch (e) {
    console.error('SDK error:', e && e.message ? e.message : e);
    return 1;
  }
}

process.exitCode = main();
