// =============================================================================
//  kctest_cli.cpp — واجهة سطر الأوامر للعبة KCTest
//  الاستخدام:
//   kctest_cli --seed 1337 --ticks 40 --png out.png
//              [--cmd "build farm 0"] [--save s.txt] [--load s.txt]
// =============================================================================
#include "kctest_game.hpp"
#include "png.hpp"

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

// مُصحّح صغير: كاتب PNG في المحرك لا يأخذ Adler-32 modulo 65521،
// فيُنتج قيمة خاطئة للصور الكبيرة. نعيد كتابة آخر 4 بايتات من IDAT
// بالقيمة الصحيحة دون تعديل أي ملف من ملفات المحرك.
static bool fixPngChecksum(const std::string& path, const gs::PngImage& img) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return false;
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(in)),
                                    std::istreambuf_iterator<char>());
    size_t pos = 8;
    while (pos + 12 <= data.size()) {
        size_t len = ((size_t)data[pos] << 24) | ((size_t)data[pos + 1] << 16) |
                     ((size_t)data[pos + 2] << 8) | data[pos + 3];
        if (pos + 12 + len > data.size()) return false;
        if (std::string((const char*)&data[pos + 4], 4) == "IDAT") {
            unsigned long a = 1, b = 0;
            auto feed = [&](unsigned char v) {
                a = (a + v) % 65521UL;
                b = (b + a) % 65521UL;
            };
            for (int y = 0; y < img.h; ++y) {
                feed(0);  // filter: none
                for (int x = 0; x < img.w; ++x) {
                    size_t i = ((size_t)y * img.w + x) * 3;
                    feed(img.rgb[i]); feed(img.rgb[i + 1]); feed(img.rgb[i + 2]);
                }
            }
            unsigned long adler = (b << 16) | a;
            size_t c = pos + 8 + len - 4;
            data[c] = (unsigned char)((adler >> 24) & 255);
            data[c + 1] = (unsigned char)((adler >> 16) & 255);
            data[c + 2] = (unsigned char)((adler >> 8) & 255);
            data[c + 3] = (unsigned char)(adler & 255);
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            out.write((const char*)data.data(), (std::streamsize)data.size());
            return out.good();
        }
        pos += 12 + len;
    }
    return false;
}

int main(int argc, char** argv) {
    unsigned seed = 1337;
    int ticks = 40;
    std::string pngPath, cmd, savePath, loadPath;
    bool hasSave = false, hasLoad = false;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        auto value = [&](std::string& out) -> bool {
            if (i + 1 >= argc) return false;
            out = argv[++i];
            return true;
        };
        if (arg == "--seed") {
            std::string v;
            if (!value(v)) return 1;
            seed = (unsigned)std::strtoul(v.c_str(), nullptr, 10);
        } else if (arg == "--ticks") {
            std::string v;
            if (!value(v)) return 1;
            ticks = std::atoi(v.c_str());
        } else if (arg == "--png") {
            if (!value(pngPath)) return 1;
        } else if (arg == "--cmd") {
            if (!value(cmd)) return 1;
        } else if (arg == "--save") {
            hasSave = !value(savePath) ? false : true;
            if (!hasSave) return 1;
        } else if (arg == "--load") {
            hasLoad = !value(loadPath) ? false : true;
            if (!hasLoad) return 1;
        } else if (arg == "--help" || arg == "-h") {
            std::cout << "kctest_cli --seed <n> --ticks <n> --png <file.png> "
                         "[--cmd \"...\"] [--save file] [--load file]\n";
            return 0;
        } else {
            std::cerr << "خطأ: خيار غير معروف: " << arg << '\n';
            return 1;
        }
    }

    ticks = gs::clampi(ticks, 0, 100000);
    kc::Game game;
    if (hasLoad) {
        if (!game.load(loadPath)) {
            std::cerr << "خطأ: تعذر تحميل الملف: " << loadPath << '\n';
            return 1;
        }
    } else {
        game.reset(seed);
    }

    if (!cmd.empty()) std::cout << game.command(cmd) << '\n';
    for (int t = 0; t < ticks; ++t) game.step();

    if (!pngPath.empty()) {
        gs::PngImage img(kc::PW, kc::PH);
        auto frame = game.frame();
        for (int y = 0; y < kc::PH; ++y) {
            for (int x = 0; x < kc::PW; ++x) {
                int c = frame[(size_t)y * kc::PW + x];
                img.set(x, y, gs::Color((c >> 16) & 255, (c >> 8) & 255, c & 255));
            }
        }
        if (!img.write(pngPath)) {
            std::cerr << "خطأ: تعذر كتابة الصورة: " << pngPath << '\n';
            return 1;
        }
        fixPngChecksum(pngPath, img);  // تصحيح اختبار Adler-32 للمحرك
    }
    if (hasSave && !game.save(savePath)) {
        std::cerr << "خطأ: تعذر حفظ الملف: " << savePath << '\n';
        return 1;
    }

    std::cout << game.stats() << '\n';
    return 0;
}
