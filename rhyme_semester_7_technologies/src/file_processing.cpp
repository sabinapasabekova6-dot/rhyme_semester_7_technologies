#include "Total_Header.h"  
using namespace std;

// Функция запрашивает имя входного файла и повторяет запрос, пока имя пустое,
// файл не открывается для чтения или файл пустой
// Возвращаемое значение:
//     Имя подходящего файла или пустая строка при вводе # или завершении ввода
string requestValidInputFile() {
    string filename;
    bool fileReady = false;
    while (!fileReady) {
        cout << "Введите имя входного файла (или # для выхода): ";
        if (!getline(cin, filename) || filename == "#") {
            return {};
        }

        // Проверка 1 не пустое  ли название  файла 
        if (filename.empty()) {
            cout << "Ошибка: имя файла не может быть пустым. Попробуйте снова.\n\n";
            continue;
        }

        // Проверка 2: открывается ли файл для чтения
        ifstream file(filename.c_str(), ios::binary);
        if (!file.is_open()) {
            cout << "Ошибка: не удалось открыть файл \"" << filename
                << "\". Проверьте названиe и попробуйте снова.\n\n";
            continue;
        }

        // Проверка 3: файл не пустой.
        file.seekg(0, ios::end);
        streampos size = file.tellg();
        file.close();

        if (size <= 0) {
            cout << "Ошибка: файл \"" << filename << "\" пустой. Введите другой файл.\n\n";
            continue;
        }

        fileReady = true;
    }
    cout << "Файл \"" << filename << "\" успешно открыт \n";
    return filename;
}

// Функция строит имя выходного файла на основе имени входного,
// убирая расширение и добавляя суффикс _numbered_sentences.txt
// Параметры:
//     inputFileName - имя входного файла
// Возвращаемое значение:
//     Имя файла с пронумерованными предложениями
string buildNumberedSentencesFileName(const string& inputFileName) {
    int dotPosition = -1; // позиция последней точки в имени файла (с неё начинается расширение, например ".txt"). Если точки в имени нет, остаётся -1.
    for (int i = (int)inputFileName.size() - 1; i >= 0; i--) {
        if (inputFileName[i] == '.') {
            dotPosition = i;
            break;
        }
    }

    
    string nameWithoutExtension;// имя файла без расширения
    if (dotPosition == -1) {
        // точки не нашли - значит, у файла вообще нет расширения,
        // используем имя целиком
        nameWithoutExtension = inputFileName;
    }
    else {
        // точку нашли - отрезаем всё начиная с неё
        nameWithoutExtension = inputFileName.substr(0, dotPosition);
    }

    return nameWithoutExtension + "_numbered_sentences.txt";
}

// Функция проверяет, считается ли байт частью буквы при разбиении текста
// на предложения по переводу строки
// Параметры:
//     ch - проверяемый байт
// Возвращаемое значение:
//     true - байт соответствует английской букве или имеет значение от 128 до 255
//     false - иначе
bool isLetterChar(char ch) {
    unsigned char c = (unsigned char)ch;

    // 1) ASCII-буквы: A-Z, a-z
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return true;

    // 2) UTF-8 continuation byte — вторая половина русской буквы в UTF-8
    if (c >= 0x80 && c <= 0xBF) return true;

    // 3) CP1251: А-Я (0xC0..0xDF), а-я (0xE0..0xFF), Ё (0xA8), ё (0xB8)
    if (c >= 0xC0) return true;
    if (c == 0xA8 || c == 0xB8) return true;

    return false;
}

// Функция проверяет, является ли символ закрывающей скобкой или закрывающей
// кавычкой, чтобы присоединить его к текущему предложению после точки, ! или ?
// Параметры:
//     ch - проверяемый байт
// Возвращаемое значение:
//     true - байт есть в списке закрывающих знаков
//     false - иначе
bool isClosingMark(char ch) {
    unsigned char c = (unsigned char)ch;
    if (c == ')') return true;   
    if (c == ']') return true;    
    if (c == '"') return true;    
    if (c == '\'') return true;  
    if (c == 0xBB) return true;   // закрывающая кавычка-"ёлочка" » 
    return false;
}

// Функция убирает пробелы, табуляцию и переводы строк с конца строки text
// перед записью предложения
// Параметры:
//     text - исходная строка
// Возвращаемое значение:
//     Строка без хвостовых пробельных символов
string trimTrailingWhitespace(string text) {
    while (text.size() > 0) {
        char lastChar = text[text.size() - 1];
        if (lastChar == ' ' || lastChar == '\n' || lastChar == '\r' || lastChar == '\t') {
            text.erase(text.size() - 1); // удаляем последний символ
        }
        else {
            break; // дошли до обычного символа - дальше чистить не нужно
        }
    }
    return text;
}

// Функция убирает хвостовые пробелы и записывает очередное пронумерованное
// предложение, если его длина больше одного байта. В любом случае очищает
// currentSentence, чтобы начать собирать следующее предложение заново
// Параметры:
//     outputFile - открытый поток для записи предложений
//     currentSentence - буфер текущего предложения, очищается после обработки
//     sentenceNumber - номер последнего записанного предложения, увеличивается при записи
void flushSentence(ofstream& outputFile, string& currentSentence, int& sentenceNumber) {
    string cleanSentence = trimTrailingWhitespace(currentSentence);

    // cleanSentence.size() > 1 отсекает "пустые" предложения из одного
    // случайного знака препинания (например, второй "." из "..")
    if (cleanSentence.size() > 1) {
        sentenceNumber = sentenceNumber + 1;
        outputFile << sentenceNumber << ") " << cleanSentence << "\n";
    }

    currentSentence = ""; // буфер готов собирать следующее предложение
}

// Функция читает входной файл, разбивает его на предложения по конечным знакам
// препинания или по переводу строки после небуквенного знака и записывает их
// пронумерованными в новый файл, каждое предложение - с новой строки
// Параметры:
//     inputFileName - имя входного файла с текстом
void writeNumberedSentences(const string& inputFileName) {
    ifstream inputFile(inputFileName.c_str());
    if (!inputFile.is_open()) {
        cout << "Ошибка: не удалось открыть файл для чтения предложений.\n";
        return;
    }

    // text - это весь входной файл, прочитанный целиком в одну строку итератор который читает все байты 
    string text((istreambuf_iterator<char>(inputFile)), istreambuf_iterator<char>());
    inputFile.close();
    if (text.size() >= 3
        && (unsigned char)text[0] == 0xEF
        && (unsigned char)text[1] == 0xBB
        && (unsigned char)text[2] == 0xBF) {
        text = text.substr(3);
    }

    string outputFileName = buildNumberedSentencesFileName(inputFileName);
    ofstream outputFile(outputFileName.c_str());
    if (!outputFile.is_open()) {
        cout << "Ошибка: не удалось создать файл \"" << outputFileName << "\".\n";
        return;
    }

    outputFile << "Пронумерованные предложения:\n\n";

    // currentSentence - буфер, в который мы постепенно собираем буквы текущего предложения, пока не найдём его конец
    string currentSentence = "";

    int sentenceNumber = 0; //  счётчик уже найденных и напечатанных предложений

    // textLength - длина всего текста в байтах (чтобы не вызывать text.size() на каждом шаге)
    int textLength = (int)text.size();

    for (int i = 0; i < textLength; i++) {
        char currentChar = text[i];

        // Обрабатываем Windows-перенос строки CRLF как один перевод строки.
        if (currentChar == '\r' && i + 1 < textLength && text[i + 1] == '\n') {
            continue;
        }

        // пока currentSentence пустой (новое предложение ещё не началось) -
        // пропускаем пробелы, табуляцию и переводы строк между предложениями
        if (currentSentence.empty() &&
            (currentChar == ' ' || currentChar == '\n' || currentChar == '\r' || currentChar == '\t')) {
            continue;
        }

        // добавляем текущий символ в собираемое предложение если это не пробельное что-то 
        currentSentence += currentChar;

        // isTerminalPunctuation - true, если текущий символ это точка, восклицательный или вопросительный знак
        bool isTerminalPunctuation = (currentChar == '.' || currentChar == '!' || currentChar == '?');

        if (isTerminalPunctuation) {
            // если сразу после этого знака препинания идут ещё точки -
            // значит, дальше продолжается троеточие (например: "...",
            // "?..", "!.."), и все эти точки нужно присоединить к этому же
            // предложению целиком, а не обрывать на первой точке
            while (i + 1 < textLength && text[i + 1] == '.') {
                i = i + 1;
                currentSentence += text[i];
            }

            // после точки/!/?/троеточия сразу может идти закрывающая скобка
            // или закрывающая кавычка - она относится к этому же предложению,
            // поэтому присоединяем все такие символы подряд
            while (i + 1 < textLength && isClosingMark(text[i + 1])) {
                i = i + 1;
                currentSentence += text[i];
            }
			// предложение закончиллось  пишем его в файл 
            flushSentence(outputFile, currentSentence, sentenceNumber);
            continue;
        }

        // если текущий символ - перевод строки, проверяем символ ПЕРЕД ним
        // (в тексте, который мы уже собрали в currentSentence)
        if (currentChar == '\n') {
            bool needFlush = false;//изначально считаем что записывать не нужно

            if (currentSentence.size() > 1) {
                char previousChar = currentSentence[currentSentence.size() - 2];//символ перед переносом 
                if (!isLetterChar(previousChar)) {//если не буква 
                    needFlush = true;//  то строка закончилась 
                }
            }

            if (needFlush) {
                flushSentence(outputFile, currentSentence, sentenceNumber);
            }
            else {
                // перенос строки внутри предложения заменяем пробелом
                currentSentence[currentSentence.size() - 1] = ' ';
            }
        }
    }

    // если после последнего символа текста в буфере что-то осталось
    // (текст закончился не точкой/!/?) - тоже записываем это как предложение
    flushSentence(outputFile, currentSentence, sentenceNumber);

    outputFile.close();

    cout << "Файл нумерованных предложений \"" << outputFileName << "\" создан.\n";
}

// Функция читает пронумерованные предложения для анализа, пропуская заголовок и пустые строки
// Параметры:
//     filename - имя файла с пронумерованными предложениями
// Возвращаемое значение:
//     Вектор строк с номерами и текстом предложений в порядке чтения
vector<string> readNumberedSentences(const string& filename) {
    vector<string> result;

    ifstream f(filename.c_str());
    if (!f.is_open()) {
        cout << "Ошибка: не удалось открыть файл \"" << filename << "\" для чтения.\n";
        return result;
    }

    string line;
    bool headerSkipped = false;

    while (getline(f, line)) {
        // пустые строки пропускаем
        if (line.empty()) continue;

        // первая непустая строка — заголовок, её пропускаем один раз
        if (!headerSkipped) {
            headerSkipped = true;
            continue;
        }

        result.push_back(line);
    }

    f.close();
    return result;
}
