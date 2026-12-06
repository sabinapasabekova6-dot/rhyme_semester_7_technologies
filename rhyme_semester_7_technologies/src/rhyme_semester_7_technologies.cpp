#include <string>
#include <filesystem>
#include <iostream>
#ifdef _WIN32
#include <windows.h>
#endif
#include "Total_Header.h"
#include "MorphRules.h"
#include "RhymesAnalysis.h"

// Настройки анализа (меняются здесь в одном месте)
const int MIN_VERB_SCORE = IdentVerbs::default_min_score; // минимальный вес глагола (0..100)
const double MIN_SIMILARITY = 0.5; // минимальная похожесть окончаний для рифмы (0.0..1.0)

// Функция проверяет существование выходного пути, чтобы запросить разрешение на перезапись
// Параметры:
//     path - путь к выходному файлу
// Возвращаемое значение:
//     true - путь существует
//     false - путь отсутствует или его не удалось проверить
bool outputExists(const string& path) {
    std::error_code error;
    return std::filesystem::exists(path, error);
}

// Функция просит подтвердить перезапись существующих результатов, затем нумерует
// предложения, ищет рифмующиеся глаголы и записывает статистику в файл
// Параметры:
//     path - путь к входному файлу с текстом
void analyzeFile(const string& path) {
    const string numberedPath = buildNumberedSentencesFileName(path);
    const string outputPath = std::filesystem::path(path).replace_extension().string() + "_result_file.txt";
    if (outputExists(numberedPath) || outputExists(outputPath)) {
        cout << "Для этого текста уже есть выходные файлы.\n"
                "Перезаписать файлы? [y/n]: ";
        string answer;
        if (!getline(cin, answer) || answer != "y") {
            cout << "Анализ отменён.\n\n";
            return;
        }
    }

    writeNumberedSentences(path);
    vector<string> sentences = readNumberedSentences(numberedPath);

    vector<RhymeStats> stats;

    if (sentences.empty()) {
        cout << "Не удалось прочитать предложения для анализа.\n";
        // НЕ выходим — ниже создадим пустой файл статистики
    } else {
        vector<VerbInfo> verbs = collect_verbs(sentences, MIN_VERB_SCORE);

        if (!verbs.empty()) {
            stats = buildRhymeStats(verbs, MIN_SIMILARITY);
        } else {
            cout << "Глаголов не найдено — файл статистики будет пустым "
                    "(только заголовок).\n";
        }
        cout << "Найдено пар рифм: " << stats.size() << "\n";
    }

    // ВСЕГДА пишем файл — даже если статистика пустая
    writeToFile(stats, outputPath);

    cout << "Готово.\n\n";
}

// Функция проверяет загрузку словаря и запускает анализ файлов
// в цикле до команды выхода или завершения ввода
// Возвращаемое значение:
//     0 - штатное завершение программы
//     1 - не загружены основные таблицы окончаний
int main() {
#ifdef _WIN32
    // Включаем UTF-8 для ввода и вывода в консоли Windows.
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
#endif
    // setlocale НЕ трогаем — оставляем "C", чтобы isalpha/isspace
    // работали только с ASCII, а UTF-8-байты >= 128 они не трогали

    cout << "Анализ рифмующихся глаголов\n\n";
    const MorphRules& rules = MorphRules::instance();
    if (rules.endingsInfinitive.empty() && rules.endingsPast.empty() && rules.endingsPresent.empty()) {
        cout << "Ошибка: не найдены файлы словаря в папке lib. "
                "Проверьте рабочую папку программы.\n";
        cin.get();
        return 1;
    }
    bool exitRequested = false;
    while (!exitRequested) {
        const string path = requestValidInputFile();
        exitRequested = path.empty();
        if (!exitRequested) {
            analyzeFile(path);
        }
    }
    cout << "Программа завершена.\n";
    return 0;
}
