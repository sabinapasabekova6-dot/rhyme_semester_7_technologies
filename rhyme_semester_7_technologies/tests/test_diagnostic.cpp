// tests/test_diagnostic.cpp
#include <gtest/gtest.h>
#include "MorphRules.h"
#include "IdentVerbs.h"

#include <fstream>
#include <string>

// ---- 1. Доступны ли файлы из текущей рабочей директории ----
TEST(Diagnostic, FilesOpenableFromCwd) {
    const char* files[] = {
        "lib/endings.txt", "lib/suffixes.txt",
        "lib/participles.txt", "lib/nominal_suffixes.txt",
        "lib/blacklist.txt",
    };
    for (const char* p : files) {
        std::ifstream f(p, std::ios::binary);
        EXPECT_TRUE(f.is_open()) << "Не открывается " << p
                                << " — вероятно, не та CWD.";
    }
}

// ---- 2. Байты файлов: UTF-8? BOM? CJK-мусор? ----
TEST(Diagnostic, RawFileBytesLookLikeUtf8) {
    const char* files[] = { "lib/endings.txt", "lib/suffixes.txt" };
    for (const char* p : files) {
        std::ifstream f(p, std::ios::binary);
        if (!f) { ADD_FAILURE() << "cannot open " << p; continue; }
        std::string data((std::istreambuf_iterator<char>(f)),
                         std::istreambuf_iterator<char>());
        if (data.size() >= 3
            && (unsigned char)data[0] == 0xEF
            && (unsigned char)data[1] == 0xBB
            && (unsigned char)data[2] == 0xBF) {
            ADD_FAILURE() << p << ": есть UTF-8 BOM. BOM сломает "
                          << "разбор [section] — сохрани без BOM.";
        }
        // ни одного байта 0xD0 — значит не кириллица UTF-8
        if (data.find("\xD0") == std::string::npos) {
            ADD_FAILURE() << p << ": нет ни одного байта 0xD0 — "
                          << "это не UTF-8 кириллица.";
        }
        // характерный мусор (褜 = E8 A4 8C)
        if (data.find("\xE8\xA4") != std::string::npos) {
            ADD_FAILURE() << p << ": найден CJK-мусор 0xE8 0xA4... — "
                          << "файл сохранён не в UTF-8, а содержимое — "
                          << "уже испорченные байты.";
        }
    }
}

// ---- 3. Что реально попало в таблицы ----
TEST(Diagnostic, LoadedTablesNonEmpty) {
    const auto& r = MorphRules::instance();
    struct Row { const char* name; size_t n; };
    Row rows[] = {
        {"endingsInfinitive",  r.endingsInfinitive.size()},
        {"endingsReflexive",   r.endingsReflexive.size()},
        {"endingsPast",        r.endingsPast.size()},
        {"endingsPresent",     r.endingsPresent.size()},
        {"endingsImperative",  r.endingsImperative.size()},
        {"suffixesVerbal",     r.suffixesVerbal.size()},
        {"suffixesNominal",    r.suffixesNominal.size()},
        {"blacklist",          r.blacklist.size()},
        {"gerundSuffixes",     r.gerundSuffixes.size()},
        {"participleSuffixes", r.participleSuffixes.size()},
    };
    for (auto& row : rows) {
        EXPECT_GT(row.n, 0u) << "Таблица " << row.name << " пуста.";
    }
}

// ---- 4. Есть ли правило "ать" (D0 B0 D1 82 D1 8C) ----
TEST(Diagnostic, InfinitiveAtRuleExists) {
    const auto& r = MorphRules::instance();
    const std::string at = "\xD0\xB0\xD1\x82\xD1\x8C";
    bool found = false;
    for (const auto& rule : r.endingsInfinitive)
        if (rule.text == at) { found = true; break; }

    EXPECT_TRUE(found) << "Правила 'ать' нет.";
}

// ---- 5. Сквозной прогон analysis_word ----
TEST(Diagnostic, AnalysisWordProbe) {
    VerbInfo r = IdentVerbs::analysis_word("читать");
    EXPECT_GT(r.score, 5) << "score=5 => ни одно окончание не совпало.";
}
