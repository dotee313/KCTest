# KCTest

لعبة استراتيجية **2D** مستقلة، مبنية على نسخة من محرك JEOLOTX C++ عبر JNI، باسم وحزمة منفصلين تماماً عن «Age of Trade Winds».

- الاسم: `KCTest`
- الحزمة: `com.kctest.game`
- المكتبة الأصلية: `libkctest.so` (ARM64 + ARM32)
- لا Termux، لا Gradle، لا اعتماديات خارجية.

## تحميل جاهز

[KCTest-v0.2.0.apk](https://github.com/dotee313/KCTest/releases/download/v0.2.0/KCTest-v0.2.0.apk) — الإصدار الحالي، مع الأصول المرخّصة.

[الإصدار القديم v0.1.0](https://github.com/dotee313/KCTest/releases/download/v0.1.0/KCTest-v0.1.0.apk)

المستودع عام، لذا يعمل الرابط مباشرة على الهاتف. يتطلب أندرويد 5.0+ ويحتوي مكتبات ARM64 وARM32.

## اللعب

- اسحب بإصبع لتحريك الخريطة، وقرّب بإصبعين.
- اضغط على مدينة لتحديدها، ثم استخدم أزرار البناء والتدريب.
- اضغط على جيش ثم زر «تحريك»، ثم اضغط الخلية الهدف.
- «استعمار» يحوّل مستوطنة محايدة مجاورة لأراضيك إلى مدينة.
- الزمن يعمل بخطوة ثابتة 0.25 ثانية في المحرك، والرسم منفصل عنه.

## البنية

- `src/` — نسخة من محرك JEOLOTX (أنواع، ضجيج، مولّد عالم، PNG...).
- `src/kctest/kctest_game.hpp` — منطق اللعبة الجديد: خريطة 64×40، اقتصاد، رؤية، أوامر، قتال، ذكاء اصطناعي، رسم بكسلي، حفظ/تحميل.
- `apps/kctest_jni.cpp` — الجسر بين Java و`kc::Game`.
- `android/app/src/main/java/com/kctest/game/` — واجهة أندرويد (خريطة، كاميرا، أزرار).
- `tools/build-apk.sh` — يبني APK موقّعاً في `dist/KCTest-v0.1.0.apk`.

> جميع الرسومات والقيم والنصوص أصلية لهذا المشروع. لم يُنسخ أي كود أو أصل من أي APK طرف ثالث.

## البناء

```sh
sh tools/build-apk.sh
```

أو على الطرفية:

```sh
g++ -std=c++17 -O2 -Isrc -Isrc/core -Isrc/render -Isrc/kctest \
    apps/kctest_cli.cpp -o kctest_cli
./kctest_cli --seed 1337 --ticks 8 --png preview.png
```
