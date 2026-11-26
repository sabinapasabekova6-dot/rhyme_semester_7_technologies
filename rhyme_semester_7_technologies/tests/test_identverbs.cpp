#include <gtest/gtest.h>
#include "IdentVerbs.h"

struct ReportData {
    int tp = 0, fp = 0, fn = 0;
    std::vector<std::tuple<std::string, int, int>> detected; // word, score, sentence#
    std::vector<std::pair<std::string, int>> false_pos;      // word, sentence#
    std::vector<std::pair<std::string, int>> false_neg;      // word, sentence#
};

void run_and_report(const std::string& title,
                    const std::vector<std::pair<std::string, std::set<std::string>>>& cases,
                    uint8_t threshold) {
    ReportData rd;

    for (size_t i = 0; i < cases.size(); ++i) {
        const auto& sentence = cases[i].first;
        const auto& expected = cases[i].second;

        IdentVerbs iv(sentence);
        auto found = iv.ident_verbs(threshold);

        std::set<std::string> found_set;
        for (const auto& f : found) {
            found_set.insert(f.verb);
            rd.detected.emplace_back(f.verb, int(f.score), int(i + 1));
        }
        for (const auto& f : found_set) {
            if (expected.count(f)) {
                ++rd.tp;
            } else {
                ++rd.fp;
                rd.false_pos.emplace_back(f, int(i + 1));
            }
        }
        for (const auto& e : expected) {
            if (!found_set.count(e)) {
                ++rd.fn;
                rd.false_neg.emplace_back(e, int(i + 1));
            }
        }
    }
	// сколько из тех что определены как глаголы, реально глаголов?
    const double precision = (rd.tp + rd.fp) ? double(rd.tp) / (rd.tp + rd.fp) : 0.0;
	// сколько из тех глаголов что в тексте, найдено?
    // const double recall = (rd.tp + rd.fn) ? double(rd.tp) / (rd.tp + rd.fn) : 0.0;

    std::cout << "\n===== " << title << " =====\n";
    std::cout << "Порог: " << int(threshold) << "   Предложений: " << cases.size() << "\n\n";

    std::cout << "--- Обнаруженные слова (score >= порога) ---\n";
    std::cout << std::left << std::setw(22) << "Слово"
              << std::setw(8) << "Score" << "Предл#\n";
    std::cout << std::string(38, '-') << "\n";
    for (const auto& [w, s, n] : rd.detected) {
        std::cout << std::left << std::setw(22) << w
                  << std::setw(8) << s << n << "\n";
    }

    if (!rd.false_pos.empty()) {
        std::cout << "\n--- Ложные срабатывания (FP) ---\n";
        for (const auto& [w, n] : rd.false_pos)
            std::cout << "  " << w << "  (предл. " << n << ")\n";
    }
    if (!rd.false_neg.empty()) {
        std::cout << "\n--- Пропущенные глаголы (FN) ---\n";
        for (const auto& [w, n] : rd.false_neg)
            std::cout << "  " << w << "  (предл. " << n << ")\n";
    }

    std::cout << "\n=====================================\n";
    std::cout << "TP (нашёл глагол)     = " << rd.tp << "\n";
    std::cout << "FP (нашёл не глагол)  = " << rd.fp << "\n";
    std::cout << "FN (пропустил глагол) = " << rd.fn << "\n";
    std::cout << "Точность (precision)  = " << std::fixed << std::setprecision(3) << precision << "\n";
    // std::cout << "Полнота (recall)      = " << std::fixed << std::setprecision(3) << recall << "\n";
    std::cout << "Порог                 = " << int(threshold) << "\n";
    std::cout << "=====================================\n";
}

// проверка корректности парсинга

TEST(Parse, SimpleSentence) {
    IdentVerbs iv("Жил да был черный кот за углом.");
    ASSERT_EQ(iv.words().size(), 7u);
    EXPECT_EQ(iv.words()[0], "жил");
    EXPECT_EQ(iv.words()[6], "углом");
}

TEST(Parse, PunctuationAttached) {
    IdentVerbs iv("И кота ненавидел: весь дом (кто-то)!");
    ASSERT_EQ(iv.words().size(), 6u);
    EXPECT_EQ(iv.words()[5], "кто-то");
}

TEST(Parse, ApostropheInsideWord) {
    IdentVerbs iv("Д'Артаньян и кто-то ещё");
    ASSERT_EQ(iv.words().size(), 4u);
    EXPECT_EQ(iv.words()[0], "д'артаньян");
    EXPECT_EQ(iv.words()[1], "и");
    EXPECT_EQ(iv.words()[2], "кто-то");
    EXPECT_EQ(iv.words()[3], "ещё");
}

TEST(Parse, DashBetweenWords) {
    IdentVerbs iv("Печь пироги - это печь нужна.");
    ASSERT_EQ(iv.words().size(), 5u);
    EXPECT_EQ(iv.words()[0], "печь");
    EXPECT_EQ(iv.words()[1], "пироги");
    EXPECT_EQ(iv.words()[2], "это");
}

TEST(Parse, LotsOfSpacesAndDots) {
    IdentVerbs iv("1)  ...тут многоточие...  и   пробелы  ");
    ASSERT_EQ(iv.words().size(), 5u);
	EXPECT_EQ(iv.words()[0], "1");
    EXPECT_EQ(iv.words()[1], "тут");
    EXPECT_EQ(iv.words()[2], "многоточие");
    EXPECT_EQ(iv.words()[3], "и");
    EXPECT_EQ(iv.words()[4], "пробелы");
}

TEST(Parse, EmptyString) {
    IdentVerbs iv("");
    EXPECT_TRUE(iv.words().empty());
}

TEST(Parse, OnlySeparators) {
    IdentVerbs iv("   !!!   ???   ");
    EXPECT_TRUE(iv.words().empty());
}

// проверка корректности нормализации

TEST(Normalize, Latin) {
    IdentVerbs iv("Hello, world!?");
    ASSERT_EQ(iv.words().size(), 2u);
    EXPECT_EQ(iv.words()[0], "hello");
    EXPECT_EQ(iv.words()[1], "world");
}

TEST(Normalize, CyrillicUpperToLower) {
    IdentVerbs iv("ПРИВЕТ Мир");
    ASSERT_EQ(iv.words().size(), 2u);
    EXPECT_EQ(iv.words()[0], "привет");
    EXPECT_EQ(iv.words()[1], "мир");
}

TEST(Normalize, YoLetter) {
    IdentVerbs iv("ЁЖИК ёжик Ёлка");
    ASSERT_EQ(iv.words().size(), 3u);
    EXPECT_EQ(iv.words()[0], "ёжик");
    EXPECT_EQ(iv.words()[1], "ёжик");
    EXPECT_EQ(iv.words()[2], "ёлка");
}

TEST(Normalize, MixedCase) {
    IdentVerbs iv("СтЕкЛо СТЕКЛО");
    ASSERT_EQ(iv.words().size(), 2u);
    EXPECT_EQ(iv.words()[0], "стекло");
    EXPECT_EQ(iv.words()[1], "стекло");
}

// ================= analysis_word: точечные проверки =================

TEST(AnalysisWord, FilterEnglish) {
    auto info = IdentVerbs::analysis_word("hello");
    EXPECT_EQ(info.score, 0);
    EXPECT_EQ(info.verb, "hello");
}

TEST(AnalysisWord, FilterTooShort) {
    auto info = IdentVerbs::analysis_word("он");
    // 2 буквы = 4 байта, но окончания нет → не глагол
    EXPECT_LT(info.score, 50);
}

TEST(AnalysisWord, Infinitive) {
    auto info = IdentVerbs::analysis_word("читать");
    EXPECT_GE(info.score, 80);
    EXPECT_EQ(info.ending, "ать");
    // "читать" = 12 байт, "ать" = 6 байт → stem = "чит"
    EXPECT_EQ(info.stem, "чит");
}

TEST(AnalysisWord, InfinitiveReflexive) {
    auto info = IdentVerbs::analysis_word("мыться");
    EXPECT_GE(info.score, 90);
    // Знак инфинитива «ть» перед постфиксом «ся».
    EXPECT_EQ(info.ending, "ться");
}

TEST(AnalysisWord, PastReflexive) {
    auto info = IdentVerbs::analysis_word("мылся");
    // Суффикс прошедшего времени «л» перед постфиксом «ся».
    EXPECT_GE(info.score, 80);
    EXPECT_EQ(info.ending, "лся");
}

TEST(AnalysisWord, Present) {
    auto info = IdentVerbs::analysis_word("читаешь");
    EXPECT_GE(info.score, 60);
    EXPECT_EQ(info.ending, "ешь");
}

TEST(IdentVerbsContext, RejectsCaseFormsAfterPrepositions) {
    IdentVerbs sentence("С\u00A0корнем выдернем дерево. Над уровнем моря пролетим "
                        "до начала дождя. В чем дело? Дёрнем верёвку, надо спешить.");
    vector<VerbInfo> all_words = sentence.analysis_all_words();
    std::set<std::string> rejected;
    for (const VerbInfo& word : all_words) {
        if (word.score == 0) rejected.insert(word.verb);
    }
    EXPECT_EQ(rejected.count("корнем"), 1u);
    EXPECT_EQ(rejected.count("уровнем"), 1u);
    EXPECT_EQ(rejected.count("начала"), 1u);

    std::set<std::string> verbs;
    for (const VerbInfo& word : sentence.ident_verbs()) verbs.insert(word.verb);
    EXPECT_EQ(verbs, (std::set<std::string>{
        "выдернем", "пролетим", "дёрнем", "спешить"
    }));
}

TEST(IdentVerbsContext, KeepsVerbAcrossPunctuation) {
    IdentVerbs sentence("Кто за? Дёрнем верёвку.");
    vector<VerbInfo> verbs = sentence.ident_verbs();
    ASSERT_EQ(verbs.size(), 1u);
    EXPECT_EQ(verbs[0].verb, "дёрнем");
}

TEST(AnalysisWord, NounEndingInL) {
    auto info = IdentVerbs::analysis_word("стол");
    EXPECT_LT(info.score, 5);
}

TEST(AnalysisWord, ProductiveSuffixBeforePastForm) {
    VerbInfo info = IdentVerbs::analysis_word("организовали");
    EXPECT_GE(info.score, 50);
    EXPECT_EQ(info.stem, "орган");
    EXPECT_EQ(info.ending, "изовали");
}

TEST(AnalysisWord, ReflexiveImperativeAndParticiple) {
    EXPECT_GE(IdentVerbs::analysis_word("улыбнись").score, 50);
    EXPECT_LT(IdentVerbs::analysis_word("умывающийся").score, 50);
}

TEST(AnalysisWord, NounSuffixBeforeInflection) {
    EXPECT_LT(IdentVerbs::analysis_word("строителю").score, 50);
    EXPECT_LT(IdentVerbs::analysis_word("учителями").score, 50);
}

TEST(AnalysisWord, FrequentVerbAndUnmarkedYo) {
    EXPECT_EQ(IdentVerbs::analysis_word("БЫЛ").score, 100);
    EXPECT_GE(IdentVerbs::analysis_word("уйдет").score, 50);
    EXPECT_GE(IdentVerbs::analysis_word("уйдёт").score, 50);
}

// ================= analysis_all_words / ident_verbs =================

TEST(IdentVerbsSentence, SimpleVerbs) {
    IdentVerbs iv("Кот бежал и спал.");
    auto verbs = iv.ident_verbs(40);
    ASSERT_EQ(verbs.size(), 2u);
    EXPECT_EQ(verbs[0].verb, "бежал");
    EXPECT_EQ(verbs[1].verb, "спал");
}

TEST(IdentVerbsSentence, InfinitiveOnly) {
    IdentVerbs iv("Он хочет читать книгу.");
    auto verbs = iv.ident_verbs(40);
    ASSERT_EQ(verbs.size(), 2u);
    EXPECT_EQ(verbs[0].verb, "хочет");
    EXPECT_EQ(verbs[1].verb, "читать");
}

// ================= отчёт по точности: text1.txt (Булгаков) =================

TEST(Accuracy, ReportOnBulgakovText1) {
    // Предложения извлечены из text1.txt и аннотированы
    std::vector<std::pair<std::string, std::set<std::string>>> cases = {
        {"Она несла в руках отвратительные, тревожные желтые цветы.",
         {"несла"}},
        {"Черт их знает, как их зовут, но они первые почему-то появляются в Москве.",
         {"знает", "зовут", "появляются"}},
        {"И эти цветы очень отчетливо выделялись на черном ее весеннем пальто.",
         {"выделялись"}},
        {"Она повернула с Тверской в переулок и тут обернулась.",
         {"повернула", "обернулась"}},
        {"По Тверской шли тысячи людей, но я вам ручаюсь, что увидела она меня одного и поглядела не то что тревожно, а даже как будто болезненно.",
         {"шли", "ручаюсь", "увидела", "поглядела"}},
        {"И меня поразила не столько ее красота, сколько необыкновенное, никем не виданное одиночество в глазах!",
         {"поразила"}},
        {"Повинуясь этому желтому знаку, я тоже свернул в переулок и пошел по ее следам.",
         {"свернул", "пошел"}},
        {"Мы шли по кривому, скучному переулку безмолвно, я по одной стороне, а она по другой.",
         {"шли"}},
        {"Я мучился, потому что мне показалось, что с нею необходимо говорить, и тревожился, что я не вымолвлю ни одного слова, а она уйдет, и я никогда ее более не увижу.",
         {"мучился", "показалось", "говорить", "тревожился", "вымолвлю", "уйдет", "увижу"}},
        {"И, вообразите, внезапно заговорила она:",
         {"вообразите", "заговорила"}},
        {"Нравятся ли вам мои цветы?",
         {"нравятся"}},
        {"Я отчетливо помню, как прозвучал ее голос, низкий довольно-таки, но со срывами, и, как это ни глупо, показалось, что эхо ударило в переулок и отразилось от желтой грязной стены.",
         {"помню", "прозвучал", "показалось", "ударило", "отразилось"}},
        {"Я быстро перешел на ее сторону и, подходя к ней, ответил:",
         {"перешел", "ответил"}},
        {"Она поглядела на меня удивленно, а я вдруг, и совершенно неожиданно, понял, что я всю жизнь любил именно эту женщину!",
         {"поглядела", "понял", "любил"}},
        {"Ничего я не говорю, - воскликнул Иван и добавил:",
         {"говорю", "воскликнул", "добавил"}},
        {"Да, она поглядела на меня удивленно, а затем, поглядев, спросила так:",
         {"поглядела", "спросила"}},
        {"Вы вообще не любите цветов?",
         {"любите"}},
        {"Я шел с нею рядом, стараясь идти в ногу, и, к удивлению моему, совершенно не чувствовал себя стесненным.",
         {"шел", "чувствовал"}},
        {"Нет, я люблю цветы, только не такие, - сказал я.",
         {"люблю", "сказал"}},
        {"Тут я пожалел о том, что это сказал, потому что она виновато улыбнулась и бросила свои цветы в канаву.",
         {"пожалел", "сказал", "улыбнулась", "бросила"}},
    };

    run_and_report("Отчёт: Булгаков (text1.txt)", cases, 50);
}

// ================= отчёт по точности: text2.txt (Жюль Верн) =================

TEST(Accuracy, ReportOnVerneText2) {
    // Предложения извлечены из text2.txt и аннотированы вручную.
    std::vector<std::pair<std::string, std::set<std::string>>> cases = {
        {"Мы поднимаемся?", {"поднимаемся"}},
        {"Нет, напротив, опускаемся!", {"опускаемся"}},
        {"Хуже того, мистер Смит, мы падаем!", {"падаем"}},
        {"Бросайте балласт!", {"бросайте"}},
        {"Последний мешок выбросили!", {"выбросили"}},
        {"Поднялся ли шар?", {"поднялся"}},
        {"Мне кажется, я слышу плеск волн.", {"кажется", "слышу"}},
        {"Властный голос скомандовал:", {"скомандовал"}},
        {"Эти слова раздались над безбрежной пустыней Тихого океана около четырёх часов пополудни 23 марта 1865 года.",
         {"раздались"}},
        {"Вероятно, все ещё помнят страшный норд-ост, внезапно поднявшийся в этом году во время весеннего равноденствия.",
         {"помнят"}},
        {"Барометр тогда упал до семисот десяти миллиметров.", {"упал"}},
        {"Ураган, не утихая, свирепствовал с 18 по 26 марта.", {"свирепствовал"}},
        {"В Америке, в Европе, в Азии, между тридцать пятым градусом северной широты и сороковым южной, он причинил неисчислимые беды.",
         {"причинил"}},
        {"Но бедствия обрушились не только на землю и море: в воздухе происходили не менее трагические события.",
         {"обрушились", "происходили"}},
        {"Подхваченный бурей, воздушный шар нёсся в облаках со скоростью девяноста миль в час.",
         {"нёсся"}},
        {"В его гондоле находилось пять пассажиров.", {"находилось"}},
        {"Откуда прилетел этот аэростат, ставший беспомощной игрушкой разъярённой стихии?",
         {"прилетел"}},
        {"Очевидно, он вылетел до начала урагана, но первые предвестники его появились ещё 18 марта; следовательно, шар, мчавшийся со скоростью не менее двух тысяч миль в сутки, должен был прилететь из очень далёких краёв.",
         {"вылетел", "появились", "прилететь", "был"}},
        {"Воздухоплаватели не имели представления о том, какое расстояние пролетел шар с момента подъёма.",
         {"имели", "пролетел"}},
        {"Увлекаемый бурей, шар нёсся над землёю, вращаясь вокруг своей оси, но воздухоплаватели не ощущали ни этого вращения, ни быстроты полёта.",
         {"нёсся", "ощущали"}},
    };

    run_and_report("Отчёт: Жюль Верн (text2.txt)", cases, 50);
}

// ================= отчёт по точности: «Мёртвые души» (Гоголь, гл.1) =================

TEST(Accuracy, ReportOnGogolDeadSouls) {
    std::vector<std::pair<std::string, std::set<std::string>>> cases = {
        {"В ворота гостиницы губернского города NN въехала довольно красивая "
         "рессорная небольшая бричка, в какой ездят холостяки: отставные "
         "подполковники, штабс-капитаны, помещики, имеющие около сотни душ "
         "крестьян, — словом, все те, которых называют господами средней руки.",
         {"въехала", "ездят", "называют"}},

        {"В бричке сидел господин, не красавец, но и не дурной наружности, "
         "ни слишком толст, ни слишком тонок; нельзя сказать, чтобы стар, "
         "однако ж и не так, чтобы слишком молод.",
         {"сидел", "сказать"}},

        {"Въезд его не произвел в городе совершенно никакого шума и не был "
         "ничем ознаменован; только два русские мужика, стоявшие у дверей "
         "кабака против гостиницы, сделали кое-какие замечания, относившиеся "
         "впрочем, более к экипажу, чем к сидевшему в нем.",
         {"произвел", "был", "сделали"}},

        {"«Вишь ты», сказал один другому: «вон какое колесо! что ты думаешь, "
         "доедет то колесо, если б случилось, в Москву или не доедет?»",
         {"сказал", "думаешь", "доедет", "случилось"}},

        {"«Доедет», отвечал другой.",
         {"доедет", "отвечал"}},

        {"«А в Казань-то, я думаю, не доедет?» — «В Казань не доедет», "
         "отвечал другой.",
         {"думаю", "доедет", "отвечал"}},

        {"Этим разговор и кончился.",
         {"кончился"}},

        {"Да еще, когда бричка подъехала к гостинице, встретился молодой "
         "человек в белых канифасовых панталонах, весьма узких и коротких, "
         "во фраке с покушеньями на моду, из-под которого видна была манишка, "
         "застегнутая тульскою булавкою с бронзовым пистолетом.",
         {"подъехала", "встретился", "была"}},

        {"Молодой человек оборотился назад, посмотрел экипаж, придержал "
         "рукою картуз, чуть не слетевший от ветра, и пошел своей дорогой.",
         {"оборотился", "посмотрел", "придержал", "пошел"}},

        {"Пока приезжий господин осматривал свою комнату, внесены были "
         "его пожитки.",
         {"осматривал", "были"}},

        {"Слуга вышел и через минуту вернулся с чайником.",
         {"вышел", "вернулся"}},

        {"Трактирный слуга отворил дверь и ввел гостя в комнату, убранную "
         "по-старинному.",
         {"отворил", "ввел"}},

        {"Оставшись один, приезжий стал раздеваться.",
         {"стал", "раздеваться"}},
    };

    run_and_report("Отчёт: Гоголь «Мёртвые души» (глава 1)", cases, 50);
}
