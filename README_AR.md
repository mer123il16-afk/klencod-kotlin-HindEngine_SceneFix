# HIND ENGINE — المرحلة 4A
المطور: Mohanad Al-Aidi — HIND GAME STUDIO
## البناء من الهاتف
1. ارفع ZIP المشروع كما هو إلى مستودع GitHub.
2. أنشئ `.github/workflows/android.yml` بمحتوى الملف الموجود داخل المشروع.
3. من Actions انتظر العلامة الخضراء ثم نزّل HindEngine-Debug-APK.
## السكربت
`function Start()`، `function Update(dt)`، `function OnCollision(name)`
الدوال: getPosition/setPosition، getRotation/setRotation، getVelocity/setVelocity، getPlayer، getInput (x, y, jump)، find(name)، spawn(id)، destroy(id)، FixedUpdate(dt)، setActive(true/false, id)، log.
للتحكم بكائن آخر: `local b = find("Ball")` ثم `getPosition(b)` و`setPosition(x, y, z, b)`.
## منطقة التحسس
فعّل «منطقة تحسس» في BoxCollider: يمر اللاعب خلالها ويُستدعى OnCollision. لا تضعها على جسم فيه Rigidbody لأنه سيسقط عبر الأرض.

## التغييرات في 4A
ملفات جديدة: engine/Ai.cpp وNav.h وScript.h وScript.cpp، وtests/native/test_nav.cpp وtest_script.cpp.
ملفات معدلة: المكونات، Engine، Physics، JNI، CMake، Gradle، واجهة Kotlin (Inspector وConsole)، الاختبارات، Workflow.

## إضافة لاحقة
- مكوّن Camera: enabled وoffset وfov وtarget. مع PlayerController يظهر مجسم اللاعب ويتحرك (منظور ثالث). انظر ENGINE_STATUS.md.
