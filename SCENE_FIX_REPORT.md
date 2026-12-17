# إصلاح فتح المشاهد
## التسلسل
ProjectsActivity.open → EditorActivity.onCreate → Native.create/setAssetRoot → loadScene → ProjectStore.readScene → JNI deserialize → SceneIO → refreshAll → الرسم.
## السبب
**لم يُعَد إنتاج العطل المحدد على الهاتف.** المشهد الافتراضي ومشاهد كل المكونات تُفتح على الحاسوب.
عيوب مؤكدة من الكود:
1. ملف يبدأ بـ BOM كان يُرفض.
2. ملف بلا TAB (مثلاً مولّد بالذكاء الاصطناعي) كان يُفتح فارغاً «بنجاح»، وقد يُحفظ الفارغ فوقه.
3. loadScene كان يمسح المشهد الحالي قبل التأكد من نجاح التحميل.
4. رسالة الخطأ بلا سبب.
## الإصلاح
SceneIO.cpp وEngine.h وjni_bridge.cpp وNative.kt وEditorActivity.kt، واختبارات في test_logic.cpp.
## الاختبارات (حاسوب)
902 ناجح، 0 فاشل. OpenGL وLua ببدائل مبسطة. مطابقة أسماء JNI: ناجحة.
## غير مختبر
ترجمة Kotlin وJNI، بناء APK، الهاتف، العرض ثلاثي الأبعاد، شاشات Hierarchy/Inspector، إغلاق التطبيق وإعادة فتحه.
## التشغيل
ارفع ZIP وابنِ Debug APK عبر android.yml. عند فشل فتح مشهد افتح تبويب السجل وانسخ سطر `Scene load failed`.
