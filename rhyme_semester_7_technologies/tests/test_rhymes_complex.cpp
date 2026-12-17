#include <gtest/gtest.h>
#include "RhymesAnalysis.h"
#include "Total_Header.h"
#include "MorphRules.h"

#include <string>
#include <vector>

using namespace std;

TEST(RhymeSimilarityTest, EmptyWords) {
    RhymeWord first = prepare_rhyme_word("");
    RhymeWord second = prepare_rhyme_word("кот");
    EXPECT_DOUBLE_EQ(compare_rhyme_words(first, second), 0.0);
}

TEST(RhymeSimilarityTest, IdenticalWords) {
    RhymeWord word = prepare_rhyme_word("бежать");
    EXPECT_DOUBLE_EQ(compare_rhyme_words(word, word), 1.0);
}

TEST(RhymeSimilarityTest, RhymePair) {
    RhymeWord first = prepare_rhyme_word("желать");
    RhymeWord second = prepare_rhyme_word("гулять");
    EXPECT_GT(compare_rhyme_words(first, second), 0.5);
}

TEST(RhymeSimilarityTest, NonRhymePair) {
    RhymeWord first = prepare_rhyme_word("делать");
    RhymeWord second = prepare_rhyme_word("любить");
    EXPECT_LT(compare_rhyme_words(first, second), 0.5);
}

TEST(RhymeSimilarityTest, PairWithUnknownStress) {
    RhymeWord first = prepare_rhyme_word("желать");
    RhymeWord second = prepare_rhyme_word("псевдогулять");
    double score = compare_rhyme_words(first, second);
    EXPECT_LT(score, 0.99);
    EXPECT_GE(score, 0.1);
}

// Проверяет, что lib/ загрузилась (нужно для IdentVerbs).
// Если нет - тест пропускается.
bool lib_loaded() {
    const MorphRules& rules = MorphRules::instance();
    if (rules.endingsInfinitive.empty()
        && rules.endingsReflexive.empty()
        && rules.endingsPast.empty()
        && rules.endingsPresent.empty()
        && rules.endingsImperative.empty()) {
        return false;
    }
    return true;
}

// Собираем глаголы и строим статистику в том же порядке, что и при анализе файла.
vector<RhymeStats> analyze_sentences(const vector<string>& sentences, uint8_t min_verb_score, double min_similarity) {
    vector<VerbInfo> verbs = collect_verbs(sentences, min_verb_score);
    vector<RhymeStats> stats = buildRhymeStats(verbs, min_similarity);
    return stats;
}

// Ищет пару в результате независимо от порядка глаголов.
// Возвращает true, если пара найдена.
bool has_pair(const vector<RhymeStats>& result,
              const string& w1, const string& w2,
              int n1, int n2)
{
    vector<int> first_sentences = {n1};
    vector<int> second_sentences = {n2};
    for (size_t k = 0; k < result.size(); ++k) {
        bool direct = (result[k].verb1 == w1 && result[k].verb2 == w2
                       && result[k].sentencesVerb1 == first_sentences
                       && result[k].sentencesVerb2 == second_sentences);
        bool reverse = (result[k].verb1 == w2 && result[k].verb2 == w1
                        && result[k].sentencesVerb1 == second_sentences
                        && result[k].sentencesVerb2 == first_sentences);
        if (direct || reverse) {
            return true;
        }
    }
    return false;
}

// Считает, сколько раз пара (в любом порядке) встречается в результате.
int count_pair(const vector<RhymeStats>& result,
               const string& w1, const string& w2)
{
    int cnt = 0;
    for (size_t k = 0; k < result.size(); ++k) {
        bool direct = (result[k].verb1 == w1 && result[k].verb2 == w2);
        bool reverse = (result[k].verb1 == w2 && result[k].verb2 == w1);
        if (direct || reverse) {
            ++cnt;
        }
    }
    return cnt;
}

// -------- базовые случаи --------

TEST(BuildRhymeStatsTest, EmptySentences) {
    vector<string> sentences;
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);
    EXPECT_TRUE(res.empty());
}

TEST(BuildRhymeStatsTest, EmptySentenceStrings) {
    vector<string> sentences;
    sentences.push_back("");
    sentences.push_back("");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);
    EXPECT_TRUE(res.empty());
}

TEST(BuildRhymeStatsTest, SingleVerbNoPairs) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    vector<string> sentences;
    sentences.push_back("1. Бежать.");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);
    EXPECT_TRUE(res.empty());
}

// -------- поиск пар --------

TEST(BuildRhymeStatsTest, RhymeInOneSentence) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    vector<string> sentences;
    sentences.push_back("1. Желать и гулять.");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);

    EXPECT_TRUE(has_pair(res, "желать", "гулять", 1, 1));
}

TEST(BuildRhymeStatsTest, RhymeAcrossSentences) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    vector<string> sentences;
    sentences.push_back("1. Желать.");
    sentences.push_back("2. Гулять.");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);

    EXPECT_TRUE(has_pair(res, "желать", "гулять", 1, 2));
}

TEST(BuildRhymeStatsTest, MultiplePairsInText) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    vector<string> sentences;
    sentences.push_back("1. Желать и гулять.");
    sentences.push_back("2. Любить и рубить.");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);

    EXPECT_TRUE(has_pair(res, "желать", "гулять", 1, 1));
    EXPECT_TRUE(has_pair(res, "любить", "рубить", 2, 2));
}

TEST(BuildRhymeStatsTest, NonRhymeNotReturned) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    vector<string> sentences;
    sentences.push_back("1. Делать и любить.");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);

    EXPECT_FALSE(has_pair(res, "делать", "любить", 1, 1));
}

// -------- пороги --------

TEST(BuildRhymeStatsTest, ExactRhymePassesHighestThreshold) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    vector<string> sentences;
    sentences.push_back("1. Желать и гулять.");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 1.0);
    EXPECT_TRUE(has_pair(res, "желать", "гулять", 1, 1));
}

TEST(BuildRhymeStatsTest, LowThresholdFindsMore) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    vector<string> sentences;
    sentences.push_back("1. Желать и псевдогулять.");
    vector<RhymeStats> strict = analyze_sentences(sentences, 50, 0.8);
    vector<RhymeStats> loose  = analyze_sentences(sentences, 50, 0.1);
    EXPECT_LT(strict.size(), loose.size());
}

TEST(BuildRhymeStatsTest, HighVerbScoreFilters) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    vector<string> sentences;
    sentences.push_back("1. Скомандовал и читал.");
    EXPECT_EQ(collect_verbs(sentences, 50).size(), 2u);
    EXPECT_TRUE(collect_verbs(sentences, 100).empty());
}

// -------- дедупликация --------

TEST(BuildRhymeStatsTest, NoDuplicatePairs) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    vector<string> sentences;
    sentences.push_back("1. Желать и гулять.");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);

    // пара «желать, гулять» должна встретиться ровно один раз
    int cnt = count_pair(res, "желать", "гулять");
    EXPECT_EQ(cnt, 1);
}

TEST(BuildRhymeStatsTest, NoDuplicateAcrossRepeatedSentences) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    // одно и то же предложение встречается дважды
    vector<string> sentences;
    sentences.push_back("1. Желать и гулять.");
    sentences.push_back("1. Желать и гулять.");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);

    ASSERT_EQ(res.size(), 1u);
    EXPECT_EQ(count_pair(res, "желать", "гулять"), 1);
    EXPECT_EQ(res[0].countVerb1, 2);
    EXPECT_EQ(res[0].countVerb2, 2);
    EXPECT_EQ(res[0].totalRhymeCount, 4);
}

// -------- номера предложений --------

TEST(BuildRhymeStatsTest, SentenceNumbersPreserved) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    vector<string> sentences;
    sentences.push_back("7. Желать.");
    sentences.push_back("13. Гулять.");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);

    EXPECT_TRUE(has_pair(res, "желать", "гулять", 7, 13));
}

TEST(BuildRhymeStatsTest, NoNumberGivesZero) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    // если номера в начале нет, num равен 0
    vector<string> sentences;
    sentences.push_back("Желать.");
    sentences.push_back("Гулять.");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);

    EXPECT_TRUE(has_pair(res, "желать", "гулять", 0, 0));
}

TEST(BuildRhymeStatsTest, MixedNumberedAndPlain) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    vector<string> sentences;
    sentences.push_back("1. Желать.");
    sentences.push_back("Гулять.");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);

    EXPECT_TRUE(has_pair(res, "желать", "гулять", 1, 0));
}

// -------- поля статистики пары --------

TEST(BuildRhymeStatsTest, RhymeStatsFieldsFilled) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    vector<string> sentences;
    sentences.push_back("3. Желать.");
    sentences.push_back("5. Гулять.");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);

    ASSERT_FALSE(res.empty());
    for (size_t k = 0; k < res.size(); ++k) {
        // проверяем, что оба слова заполнены и различаются
        EXPECT_FALSE(res[k].verb1.empty());
        EXPECT_FALSE(res[k].verb2.empty());
        EXPECT_NE(res[k].verb1, res[k].verb2);
        // среди результатов ожидаем пару «желать, гулять» с номерами 3 и 5
    }
    EXPECT_TRUE(has_pair(res, "желать", "гулять", 3, 5));
}

TEST(BuildRhymeStatsTest, IdenticalWordsDoNotFormPair) {
    if (!lib_loaded()) {
        GTEST_SKIP() << "lib/ не загружена";
    }
    vector<string> sentences;
    sentences.push_back("1. Бежать.");
    sentences.push_back("2. Бежать.");
    vector<RhymeStats> res = analyze_sentences(sentences, 50, 0.5);
    EXPECT_TRUE(res.empty());
}
