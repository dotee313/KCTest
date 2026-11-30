// =============================================================================
//  kctest_jni.cpp - واجهة أندرويد (JNI) للعبة KCTest
//  تربط واجهة Java بمحرك kc::Game المكتوب على محرك JEOLOTX.
// =============================================================================
#include "kctest/kctest_game.hpp"

#include <jni.h>

#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

static kc::Game* g_game = nullptr;
static std::string g_filesDir;

static std::string fromJava(JNIEnv* env, jstring s) {
    if (!s) return std::string();
    const char* p = env->GetStringUTFChars(s, nullptr);
    std::string out(p ? p : "");
    if (p) env->ReleaseStringUTFChars(s, p);
    return out;
}

static jstring toJava(JNIEnv* env, const std::string& s) {
    return env->NewStringUTF(s.c_str());
}

// يجعل أوامر الحفظ/التحميل تعمل داخل مجلد بيانات التطبيق على أندرويد
static std::string localize(const std::string& cmd) {
    if (cmd == "save") return "save " + g_filesDir + "/kctest_save.txt";
    if (cmd == "load") return "load " + g_filesDir + "/kctest_save.txt";
    return cmd;
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_kctest_game_MainActivity_nativeInit(JNIEnv* env, jclass, jstring jdir) {
    g_filesDir = fromJava(env, jdir);
    delete g_game;
    g_game = new kc::Game();
    g_game->reset(1337);

    std::ostringstream out;
    out << "KCTest — استراتيجية 2D على محرك C++\n"
        << "✓ الخريطة جاهزة (64×40 خلية). أنت اللاعب الأزرق.\n"
        << "اسحب للتحريك، قرّب بإصبعين، واضغط على مدينة أو جيش لتحديده.\n";
    return toJava(env, out.str());
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_kctest_game_MainActivity_nativeAbout(JNIEnv* env, jclass) {
    if (g_game) return toJava(env, g_game->about());
    return toJava(env, "KCTest — محرك C++ عبر JNI، واجهة أندرويد مستقلة.\n");
}

extern "C" JNIEXPORT jint JNICALL
Java_com_kctest_game_MainActivity_nativeStep(JNIEnv*, jclass) {
    if (!g_game) return -1;
    g_game->step();
    return (jint)g_game->tick();
}

extern "C" JNIEXPORT jintArray JNICALL
Java_com_kctest_game_MainActivity_nativeFrame(JNIEnv* env, jclass) {
    if (!g_game) return nullptr;
    std::vector<int> pixels = g_game->frame();
    if (pixels.empty()) return nullptr;
    jintArray arr = env->NewIntArray((jsize)pixels.size());
    if (!arr) return nullptr;
    env->SetIntArrayRegion(arr, 0, (jsize)pixels.size(),
                           reinterpret_cast<const jint*>(pixels.data()));
    return arr;
}

extern "C" JNIEXPORT jint JNICALL
Java_com_kctest_game_MainActivity_nativeWidth(JNIEnv*, jclass) {
    return (jint)kc::PW;
}

extern "C" JNIEXPORT jint JNICALL
Java_com_kctest_game_MainActivity_nativeHeight(JNIEnv*, jclass) {
    return (jint)kc::PH;
}

extern "C" JNIEXPORT jint JNICALL
Java_com_kctest_game_MainActivity_nativeTileAt(JNIEnv*, jclass, jint px, jint py) {
    if (!g_game) return -1;
    return (jint)g_game->tileAt((int)px, (int)py);
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_kctest_game_MainActivity_nativeTileInfo(JNIEnv* env, jclass, jint idx) {
    if (!g_game) return toJava(env, "✗ اللعبة غير مهيّأة بعد.\n");
    return toJava(env, g_game->tileInfo((int)idx));
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_kctest_game_MainActivity_nativeStats(JNIEnv* env, jclass) {
    if (!g_game) return toJava(env, "جارٍ التهيئة...\n");
    return toJava(env, g_game->stats());
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_kctest_game_MainActivity_nativeCommand(JNIEnv* env, jclass, jstring jcmd) {
    if (!g_game) return toJava(env, "✗ اللعبة غير مهيّأة بعد.\n");
    std::string cmd = localize(fromJava(env, jcmd));
    if (cmd.empty()) return toJava(env, "");
    return toJava(env, g_game->command(cmd));
}

extern "C" JNIEXPORT jintArray JNICALL
Java_com_kctest_game_MainActivity_nativeSelection(JNIEnv* env, jclass) {
    if (!g_game) return nullptr;
    std::array<int, 3> s = g_game->selection();
    jint out[3] = { (jint)s[0], (jint)s[1], (jint)s[2] };
    jintArray arr = env->NewIntArray(3);
    if (arr) env->SetIntArrayRegion(arr, 0, 3, out);
    return arr;
}

// خريطة الطبقة المراكبة: 4 بايتات لكل خلية (terrain, resource, owner, vision).
extern "C" JNIEXPORT jbyteArray JNICALL
Java_com_kctest_game_MainActivity_nativeTiles(JNIEnv* env, jclass) {
    if (!g_game) return nullptr;
    std::vector<unsigned char> tiles = g_game->tileView();
    if (tiles.empty()) return nullptr;
    jbyteArray arr = env->NewByteArray((jsize)tiles.size());
    if (!arr) return nullptr;
    env->SetByteArrayRegion(arr, 0, (jsize)tiles.size(),
                            reinterpret_cast<const jbyte*>(tiles.data()));
    return arr;
}

// الكيانات المرئية: سجلات من 7 أعداد (type,id,x,y,owner,kind,hp).
extern "C" JNIEXPORT jintArray JNICALL
Java_com_kctest_game_MainActivity_nativeEntities(JNIEnv* env, jclass) {
    if (!g_game) return nullptr;
    std::vector<int> entities = g_game->entities();
    if (entities.empty()) return nullptr;
    jintArray arr = env->NewIntArray((jsize)entities.size());
    if (!arr) return nullptr;
    env->SetIntArrayRegion(arr, 0, (jsize)entities.size(),
                           reinterpret_cast<const jint*>(entities.data()));
    return arr;
}
