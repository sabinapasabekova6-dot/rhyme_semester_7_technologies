#pragma once
#include <cstdint>
#include <string>
#include <vector>
using namespace std;

// Морфема и её вес (1..100)
struct MorphemeRule {
    string text; // текст морфемы
    uint8_t score = 0; // вес совпадения
};

struct MorphRules {
    // Окончания по группам
    vector<MorphemeRule> endingsInfinitive;
    vector<MorphemeRule> endingsReflexive;
    vector<MorphemeRule> endingsPast;
    vector<MorphemeRule> endingsPresent;
    vector<MorphemeRule> endingsImperative;

    // Типовые границы формы внутри взвешенных хвостов
    vector<string> formsInfinitive;
    vector<string> formsPast;
    vector<string> formsPresent;
    vector<string> formsImperative;

    // Суффиксы
    vector<MorphemeRule> suffixesVerbal; // глагольные
    vector<string> suffixesNominal; // именные

    // Списки исключений и неглагольных форм (причастия и деепричастия)
    vector<string> blacklist;
    vector<string> gerundSuffixes;
    vector<string> participleSuffixes;

    // Функция читает пять файлов .txt из каталога "lib/"
    // и раскладывает содержимое по полям структуры для распознавания глаголов
    // Возвращаемое значение:
    //     true - загружено хотя бы одно правило с весом, исключение
    //            или суффикс из списка причастий, деепричастий или именных форм
    //     false - иначе
    bool load_from_lib();

    // Функция возвращает единственный экземпляр правил, заполненный при первом обращении
    // Возвращаемое значение:
    //     Ссылка на статический словарь MorphRules
    static const MorphRules& instance();
};
