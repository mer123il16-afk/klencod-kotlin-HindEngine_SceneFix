# تقرير البناء
- APK Debug/Release: **لم يُبنَ**. لا توجد روابط.
- CMake/NDK/Gradle/kotlinc: غير متوفرة في بيئة التطوير، ولم يُشغَّل GitHub Actions.
- Workflow: `.github/workflows/android.yml` يبني ويختبر ويحفظ APK والسجلات.
- Lua 5.4.6 يُنزَّل عبر CMake مع SHA256 المطابق لـ lua.org/ftp.
- إصلاحات إعداد البناء: إزالة continue-on-error، تثبيت ndkVersion، منع إخفاء أخطاء kotlinc في اختبار JVM.
