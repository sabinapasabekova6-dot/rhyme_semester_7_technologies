#include "RhymesAnalysis.h"
#include <fstream>
#include <sstream>
#include <unordered_map>

// Функция определяет длину последнего символа UTF-8 по байтам продолжения,
// чтобы сравнивать строки с конца по целым символам
// Параметры:
//     s - входная строка
// Возвращаемое значение:
//     длина последнего символа в байтах или 0 для пустой строки
size_t last_char_bytes(string_view s) {
	if (s.empty()) return 0;
	size_t i = s.size() - 1;
	while (i > 0 && (static_cast<unsigned char>(s[i]) & 0xC0) == 0x80)
		--i;
	return s.size() - i;
}

// Функция считает символы UTF-8 по начальным байтам для оценки длины совпадения
// Параметры:
//     s - входная строка
// Возвращаемое значение:
//     количество символов
size_t count_chars(string_view s) {
	size_t n = 0;
	for (unsigned char c : s)
		if ((c & 0xC0) != 0x80) ++n;
	return n;
}

// Функция проверяет, является ли символ русской гласной, сверяя его со списком
// Параметры:
//     ch - проверяемый символ в UTF-8
// Возвращаемое значение:
//     true - символ является гласной
//     false - символ отсутствует в списке гласных
bool is_vowel(string_view ch) {
    static const string_view vowels[] = {
        "а","е","ё","и","о","у","ы","э","ю","я"
    };
    for (auto v : vowels) 
		if(ch == v) 
			return true;
    return false;
}

// Функция проверяет, является ли символ русской согласной, сверяя его со списком
// Параметры:
//     ch - проверяемый символ в UTF-8
// Возвращаемое значение:
//     true - символ является согласной
//     false - символ отсутствует в списке согласных
bool is_consonant(string_view ch) {
    static const string_view consonants[] = {
        "б","в","г","д","ж","з","й","к","л","м",
        "н","п","р","с","т","ф","х","ц","ч","ш","щ"
    };
    for (auto v : consonants) 
		if(ch == v) 
			return true;
    return false;
}

// Функция переводит русские и английские буквы в нижний регистр
// для сравнения слов без учёта регистра
// Параметры:
//     word - входное слово в UTF-8
// Возвращаемое значение:
//     копия слова в нижнем регистре
string lower_word(string_view word) {
    string result(word);
    size_t i = 0;
    while (i < result.size()) {
        unsigned char c = static_cast<unsigned char>(result[i]);
        if (c < 128) {
            if (c >= 'A' && c <= 'Z') result[i] = static_cast<char>(c + 0x20);
            ++i;
        } else if (c == 0xD0 && i + 1 < result.size()) {
            unsigned char b = static_cast<unsigned char>(result[i + 1]);
            if (b >= 0x90 && b <= 0x9F) {          // А..П
                result[i + 1] = static_cast<char>(b + 0x20);
            } else if (b >= 0xA0 && b <= 0xAF) {   // Р..Я
                result[i]     = static_cast<char>(0xD1);
                result[i + 1] = static_cast<char>(b - 0x20);
            } else if (b == 0x81) {                // Ё
                result[i]     = static_cast<char>(0xD1);
                result[i + 1] = static_cast<char>(0x91);
            }
            i += 2;
        } else {
            ++i;
        }
    }
    return result;
}

// Функция определяет длину первого символа UTF-8 по байтам продолжения,
// чтобы читать строку по одному символу
// Параметры:
//     text - непустая входная строка
// Возвращаемое значение:
//     длина первого символа в байтах
size_t first_char_bytes(string_view text) {
    size_t size = 1;
    while (size < text.size() && (static_cast<unsigned char>(text[size]) & 0xC0) == 0x80) {
        ++size;
    }
    return size;
}

// Функция оглушает и озвончает согласные по соседним звукам и оглушает
// звонкие согласные на конце слова для фонетической записи
// Параметры:
//     sounds - последовательность звуков, изменяемая на месте
void assimilate_voicing(vector<string_view>& sounds) {
    const string_view voiced[] = {"б", "в", "г", "д", "ж", "з"};
    const string_view unvoiced[] = {"п", "ф", "к", "т", "ш", "с"};
    bool devoice = true; // конец слова
    bool voice = false;
    for (size_t i = sounds.size(); i > 0; --i) {
        string_view& sound = sounds[i - 1];
        for (size_t j = 0; j < 6; ++j) {
            if (devoice && sound == voiced[j]) {
                sound = unvoiced[j];
                break;
            }
            if (voice && sound == unvoiced[j]) {
                sound = voiced[j];
                break;
            }
        }

        devoice = sound == "п" || sound == "ф" || sound == "к" || sound == "т"
               || sound == "ш" || sound == "с" || sound == "х" || sound == "ц"
               || sound == "ч" || sound == "щ";
        // "в" само оглушается, но не озвончает предыдущий согласный.
        voice = sound == "б" || sound == "г" || sound == "д" || sound == "ж" || sound == "з";
    }
}

// Функция преобразует слово в упрощённую фонетическую запись для сравнения звучания,
// учитывая йотированные гласные, возвратные окончания и звонкость согласных
// Параметры:
//     word - входное слово в UTF-8
// Возвращаемое значение:
//     фонетическая запись без учёта ударений и редукции гласных
string to_phonetic(string_view word) {
    string lword = lower_word(word);
    string_view remaining = lword;
    string_view previous;
    vector<string_view> sounds;
    while (!remaining.empty()) {
        if (remaining == "тся" || remaining == "ться") {
            sounds.push_back("ц");
            sounds.push_back("а");
            break;
        }

        size_t bytes = first_char_bytes(remaining);
        string_view ch = remaining.substr(0, bytes);
        string_view vowel;
        if (ch == "я") vowel = "а";
        else if (ch == "ю") vowel = "у";
        else if (ch == "ё") vowel = "о";
        else if (ch == "е") vowel = "э";

        if (!vowel.empty()) {
            if (previous.empty() || previous == "ь" || previous == "ъ" || is_vowel(previous)) {
                sounds.push_back("й");
            }
            sounds.push_back(vowel);
        } else if (ch != "ь" && ch != "ъ") {
            if (ch == "и" && (previous == "ж" || previous == "ш")) ch = "ы";
            sounds.push_back(ch);
        }
        previous = ch;
        remaining.remove_prefix(bytes);
    }

    assimilate_voicing(sounds);
    string result;
    result.reserve(lword.size());
    for (string_view sound : sounds) result.append(sound);
    return result;
}


// Функция считает совпадающие символы с конца двух строк до первого различия,
// чтобы определить длину общего фонетического хвоста
// Параметры:
//     a - первая строка в UTF-8
//     b - вторая строка в UTF-8
// Возвращаемое значение:
//     длина общего суффикса в символах
size_t common_suffix_len(string_view a, string_view b) {
    size_t count = 0;
    while (!a.empty() && !b.empty()) {
        size_t la = last_char_bytes(a);
        size_t lb = last_char_bytes(b);
        if (la != lb) break; // разная ширина -> символы разные
        if (a.substr(a.size() - la) != b.substr(b.size() - lb)) break;
        a.remove_suffix(la);
        b.remove_suffix(lb);
        ++count;
    }
    return count;
}

// Функция проверяет окончание строки по точному совпадению,
// чтобы сопоставлять фонетические хвосты
// Параметры:
//     text - проверяемая строка
//     tail - искомое окончание
// Возвращаемое значение:
//     true - строка заканчивается указанным окончанием
//     false - окончание отличается или длиннее строки
bool phonetic_ends_with(string_view text, string_view tail) {
	// если длина слова меньше подстроки, то выход
    if (text.size() < tail.size()) return false;
	// если подстрока == переданному окончанию 
    return text.substr(text.size() - tail.size()) == tail;
}

// Функция оценивает совпадение фонетических записей по общему суффиксу
// относительно длины более короткой записи и снижает оценку для слабых совпадений
// Параметры:
//     phonetic_a - фонетическая запись первого слова
//     phonetic_b - фонетическая запись второго слова
// Возвращаемое значение:
//     оценка от 0 до 1 с учётом длины суффикса и поправок на слабые совпадения
double similarity(string_view phonetic_a, string_view phonetic_b) {
    if (phonetic_a.empty() || phonetic_b.empty()) {
        return 0.0;
    }

    size_t ca = count_chars(phonetic_a);
    size_t cb = count_chars(phonetic_b);
    size_t min_c = ca;
    if (cb < min_c) {
        min_c = cb;
    }
    if (min_c == 0) {
        return 0.0;
    }
    size_t common = common_suffix_len(phonetic_a, phonetic_b);
    double res = static_cast<double>(common) / static_cast<double>(min_c);
    if (res == 1.0 || common == 0) return res;

    // Для кириллической рифмы нужен общий гласный перед возвратным
    // хвостом: "ца" или "са" сами по себе не дают рифму.
    string_view tail = phonetic_a;
    if (phonetic_ends_with(tail, "ца") || phonetic_ends_with(tail, "са")) tail.remove_suffix(4);
    bool shared_vowel = false;
    bool cyrillic_tail = false;
    size_t remaining = common;
    if (tail.size() != phonetic_a.size()) {
        if (remaining <= 2) return 0.0;
        remaining -= 2;
    }
    for (size_t i = 0; i < remaining && !tail.empty(); ++i) {
        size_t bytes = last_char_bytes(tail);
        string_view sound = tail.substr(tail.size() - bytes);
        if (is_vowel(sound)) shared_vowel = true;
        if (is_consonant(sound)) cyrillic_tail = true;
        tail.remove_suffix(bytes);
    }
    if (cyrillic_tail && !shared_vowel) return 0.0;

    // Совпадение только по продуктивному суффиксу и "ть" - слабый
    // сигнал: у "рисовать" и "чувствовать" одинаковые хвосты на письме.
    if (common == 4 && (phonetic_ends_with(phonetic_a, "оват") || phonetic_ends_with(phonetic_a, "эват"))) {
        res *= 0.8;
    }
    return res;
}


// Функция ищет пару по словам и номерам предложений в готовом результате,
// чтобы отсеять повторные пары независимо от порядка слов и номеров
// Параметры:
//     result - список ранее добавленных пар
//     kn1 - меньший номер предложения в паре
//     kn2 - больший номер предложения в паре
//     kw1 - первое слово пары в порядке сравнения строк
//     kw2 - второе слово пары в порядке сравнения строк
// Возвращаемое значение:
//     true - пара уже есть в списке
//     false - совпадение отсутствует
bool is_duplicate(const vector<VerbStruct>& result,
					uint64_t kn1, uint64_t kn2,
					const string& kw1, const string& kw2){
	for (size_t k = 0; k < result.size(); ++k) {
		uint64_t rn1 = result[k].num_verb1;
		uint64_t rn2 = result[k].num_verb2;
		if (rn1 > rn2) {
			uint64_t t = rn1;
			rn1 = rn2;
			rn2 = t;
		}
		string rw1 = result[k].verb1;
		string rw2 = result[k].verb2;
		if (rw1 > rw2) {
			string t = rw1;
			rw1 = rw2;
			rw2 = t;
		}
		if (rn1 == kn1 && rn2 == kn2 && rw1 == kw1 && rw2 == kw2) {
			return true;
		}
	}
	return false;
}

// Функция извлекает номер предложения из начала строки и отделяет его от текста
// Параметры:
//     body - строка, из которой при успешном разборе убираются номер и его знаки препинания
// Возвращаемое значение:
//     номер предложения или 0 при отсутствии номера
uint64_t extract_sentence_num(string_view& body) {
	size_t i = 0;
	while (i < body.size()) {
		unsigned char c = static_cast<unsigned char>(body[i]);
		if (!isspace(c)) {
			break;
		}
		++i;
	}

	size_t start = i;
	while (i < body.size()) {
		if (body[i] < '0' || body[i] > '9') {
			break;
		}
		++i;
	}

	if (i == start) {
		return 0;
	}

	// Если после цифр идёт буква, это не номер
	if (i < body.size()) {
		unsigned char c = static_cast<unsigned char>(body[i]);
		if (isalpha(c)) {
			return 0;
		}
	}

	uint64_t val = 0;
	for (size_t k = start; k < i; ++k) {
		val = val * 10 + static_cast<uint64_t>(body[k] - '0');
	}

	// Пропускаем пунктуацию сразу после номера
	while (i < body.size()) {
		char c = body[i];
		if (c == '.' || c == ')' || c == ':' || c == ',' || c == '-') {
			++i;
		} else {
			break;
		}
	}

	body = body.substr(i);
	return val;
}

// Функция заменяет ё на е в ключе словаря ударений, чтобы объединить варианты написания
// Параметры:
//     word - словоформа в нижнем регистре
// Возвращаемое значение:
//     ключ, общий для написаний с е и ё
string stress_key(string word) {
    size_t pos = word.find("ё");
    while (pos != string::npos) {
        word.replace(pos, 2, "е");
        pos = word.find("ё", pos + 2);
    }
    return word;
}

// Функция строит фонетический хвост от ударной гласной для сравнения рифм,
// убирая лишний начальный "й" и учитывая произношение "и" после "ж" и "ш"
// Параметры:
//     word - исходная словоформа в UTF-8
//     offset - смещение начала ударной гласной в байтах
// Возвращаемое значение:
//     фонетическая запись от ударной гласной до конца слова
string stressed_tail(string_view word, size_t offset) {
    string_view tail = word.substr(offset);
    string phonetic = to_phonetic(tail);
    // При обработке отдельного хвоста "е", "ё", "ю", "я" получают
    // начальный "й". В рифме отсчёт начинается с самой гласной.
    if (phonetic.find("й") == 0) phonetic.erase(0, 2);
    if (offset >= 2 && tail.substr(0, 2) == "и") {
        string_view previous = word.substr(offset - 2, 2);
        if (previous == "ж" || previous == "ш") phonetic.replace(0, 2, "ы");
    }
    return phonetic;
}

// Функция загружает словарь ударений и готовит хвосты словоформ по номеру
// ударной гласной, чтобы использовать готовые записи при сравнении рифм
// Возвращаемое значение:
//     таблица словоформ и ударных хвостов из lib/stress.txt
//     пустая таблица при отсутствии читаемых записей
unordered_map<string, string> load_verb_stress() {
    unordered_map<string, string> tails;
    ifstream input("lib/stress.txt");
    string line;
    while (getline(input, line)) {
        istringstream row(line);
        string word;
        size_t stress = 0;
        string extra;
        if (!(row >> word >> stress) || stress == 0 || (row >> extra)) continue;

        size_t vowels = 0;
        for (size_t pos = 0; pos < word.size();) {
            string_view remaining(word.data() + pos, word.size() - pos);
            size_t bytes = first_char_bytes(remaining);
            string_view ch = remaining.substr(0, bytes);
            if (is_vowel(ch)) ++vowels;
            if (vowels == stress) {
                string key = stress_key(word);
                string tail = stressed_tail(word, pos);
                auto entry = tails.emplace(key, tail);
                if (!entry.second && entry.first->second != tail) entry.first->second.clear();
                break;
            }
            pos += bytes;
        }
    }
    return tails;
}

// Функция подготавливает словоформу для сравнения рифм
// по фонетической записи, положению ударения и мягкости конечного т
// Параметры:
//     word - входная словоформа в UTF-8
// Возвращаемое значение:
//     полная фонетическая запись, ударный хвост при известном ударении
//     и признак мягкого т в конце слова
RhymeWord prepare_rhyme_word(string_view word) {
    RhymeWord result;
    string lower = lower_word(word); // приводим слова к нижнему регистру
    result.phonetic = to_phonetic(lower); // перевод слова в фонетическую форму
	// проверка на мягкие знаки в окончаниях -ть и -дь
    result.soft_final_t = phonetic_ends_with(lower, "ть") || phonetic_ends_with(lower, "дь");

    size_t vowels = 0;
    size_t last_vowel = 0;
    size_t yo = string::npos;
    for (size_t pos = 0; pos < lower.size();) {
        string_view remaining(lower.data() + pos, lower.size() - pos);
        size_t bytes = first_char_bytes(remaining);
        string_view ch = remaining.substr(0, bytes);
        if (is_vowel(ch)) {
            ++vowels;
            last_vowel = pos;
        } else if (!is_consonant(ch) && ch != "ь" && ch != "ъ") {
            return result;
        }
        if (ch == "ё") {
            if (yo != string::npos) return result;
            yo = pos;
        }
        pos += bytes;
    }

    if (yo != string::npos) {
        result.stressed_tail = stressed_tail(lower, yo);
    } else if (vowels == 1) {
        result.stressed_tail = stressed_tail(lower, last_vowel);
    } else if (vowels > 1) {
        static const unordered_map<string, string> tails = load_verb_stress();
        auto entry = tails.find(lower);
        if (entry != tails.end()) result.stressed_tail = entry->second;
    }
    return result;
}

// Функция сравнивает подготовленные словоформы с учётом ударения и мягкости
// конечного т, чтобы оценить рифму
// Параметры:
//     w1 - первая подготовленная словоформа
//     w2 - вторая подготовленная словоформа
// Возвращаемое значение:
//     0 - мягкость общего конечного "т" различается, ударные хвосты отличаются
//     или единственный известный ударный хвост не совпадает с концом второго слова
//     1 - известные ударные хвосты совпадают при одинаковой мягкости
//     оценка по общему суффиксу в остальных случаях
double compare_rhyme_words(const RhymeWord& w1, const RhymeWord& w2) {
    if (w1.soft_final_t != w2.soft_final_t &&
        phonetic_ends_with(w1.phonetic, "т") && phonetic_ends_with(w2.phonetic, "т")) {
        return 0.0;
    }
    if (!w1.stressed_tail.empty() && !w2.stressed_tail.empty()) {
        if (w1.stressed_tail == w2.stressed_tail) return 1.0;
        return 0.0;
    }
    // Если ударение известно у одного слова, совпадение должно начинаться
    // не позже его ударной гласной.
    if (!w1.stressed_tail.empty() && !phonetic_ends_with(w2.phonetic, w1.stressed_tail)) {
        return 0.0;
    }
    if (!w2.stressed_tail.empty() && !phonetic_ends_with(w1.phonetic, w2.stressed_tail)) {
        return 0.0;
    }
    return similarity(w1.phonetic, w2.phonetic);
}

// Функция подготавливает два глагола и оценивает их рифму по звучанию и ударению
// Параметры:
//     w1 - данные первого глагола
//     w2 - данные второго глагола
// Возвращаемое значение:
//     коэффициент рифмы от 0 до 1
double rhyme_similarity(const VerbInfo& w1, const VerbInfo& w2) {
    RhymeWord p1 = prepare_rhyme_word(w1.verb);
    RhymeWord p2 = prepare_rhyme_word(w2.verb);
    return compare_rhyme_words(p1, p2);
}

// Функция проверяет, проходит ли пара глаголов порог рифмы по коэффициенту сходства
// Параметры:
//     w1 - данные первого глагола
//     w2 - данные второго глагола
//     min_similarity - минимальная оценка рифмы
// Возвращаемое значение:
//     true - оценка равна порогу или выше
//     false - оценка ниже порога
bool is_rhyme(const VerbInfo& w1, const VerbInfo& w2,
				double min_similarity)
{
	double sim = rhyme_similarity(w1, w2);
	if (sim >= min_similarity) {
		return true;
	}
	return false;
}



// Функция считает совпадающие символы с начала двух строк до первого различия,
// чтобы определить длину общего начала
// Параметры:
//     a - первая строка в UTF-8
//     b - вторая строка в UTF-8
// Возвращаемое значение:
//     длина общего начала в символах
size_t common_prefix_len(string_view a, string_view b) {
    size_t count = 0;
    size_t i = 0;
    while (i < a.size() && i < b.size()) {
        unsigned char c = static_cast<unsigned char>(a[i]);
        size_t len = 1; // сколько байт занимает символ, судя по первому байту
        if ((c & 0xE0) == 0xC0) {
            len = 2;
        } else if ((c & 0xF0) == 0xE0) {
            len = 3;
        } else if ((c & 0xF8) == 0xF0) {
            len = 4;
        }
        if (i + len > a.size() || i + len > b.size()) {
            break;
        }
        if (a.substr(i, len) != b.substr(i, len)) {
            break;
        }
        ++count;
        i = i + len; // i растет на каждом шаге, цикл конечный
    }
    return count;
}

// Функция оценивает, являются ли два слова одинаковыми или однокоренными
// по совпадению слов, их основ или общего начала
// Параметры:
//     word1 - первое сравниваемое слово
//     stem1 - предполагаемая основа первого слова, может быть пустой
//     word2 - второе сравниваемое слово
//     stem2 - предполагаемая основа второго слова, может быть пустой
// Возвращаемое значение:
//     true - слова или непустые основы совпадают либо общее начало
//     занимает не меньше половины более короткого слова
//     false - слова считаются разнокоренными по этим признакам
// bool is_same_root(const string& word1, const string& stem1,
//                   const string& word2, const string& stem2) {
//     // одно и то же слово
//     if (word1 == word2) {
//         return true;
//     }
//     // у обоих найдена одинаковая основа (арестовали - арестовать)
//     if (!stem1.empty() && stem1 == stem2) {
//         return true;
//     }
//     // общее начало занимает половину более короткого слова или больше
//     size_t len1 = count_chars(word1);
//     size_t len2 = count_chars(word2);
//     size_t shorter = len1;
//     if (len2 < shorter) {
//         shorter = len2;
//     }
//     size_t prefix = common_prefix_len(word1, word2);
//     if (prefix * 2 >= shorter) {
//         return true;
//     }
//     return false;
// }

// Функция собирает глаголы из всех предложений по порогу веса и сохраняет номера,
// чтобы учитывать каждое вхождение при поиске рифм
// Параметры:
//     sentences - строки пронумерованных предложений
//     min_verb_score - минимальный вес для распознавания глагола
// Возвращаемое значение:
//     список с одной записью на каждое найденное вхождение глагола
vector<VerbInfo> collect_verbs(const vector<string>& sentences,
                               uint8_t min_verb_score) {
    vector<VerbInfo> all_verbs;
    for (size_t i = 0; i < sentences.size(); ++i) {
        string_view body = sentences[i];
        uint64_t num = extract_sentence_num(body);
        string body_str(body);
        if (body_str.empty()) {
            continue;
        }

        IdentVerbs iv(body_str);
        vector<VerbInfo> verbs = iv.ident_verbs(min_verb_score);
        for (size_t k = 0; k < verbs.size(); ++k) {
            verbs[k].num = num;
            all_verbs.push_back(verbs[k]);
        }
    }
    return all_verbs;
}

// Функция ищет рифмы между вхождениями глаголов в предложениях, сравнивая
// их фонетические записи и отбрасывая повторы
// Параметры:
//     sentences - строки пронумерованных предложений
//     min_verb_score - минимальный вес для распознавания глагола
//     min_similarity - минимальная оценка рифмы
// Возвращаемое значение:
//     список пар с номерами предложений без повторов пары слов и номеров
vector<VerbStruct> find_rhymes(
    const vector<string>& sentences,
    uint8_t min_verb_score,
    double min_similarity)
{
    vector<VerbStruct> result;
    if (sentences.empty()) {
        return result;
    }

    // Собираем все глаголы из всех предложений
    vector<VerbInfo> all_verbs = collect_verbs(sentences, min_verb_score);

    if (all_verbs.size() < 2) {
        return result;
    }

    // Кэшируем фонетические формы, чтобы не считать их повторно
    vector<RhymeWord> phon(all_verbs.size());
    for (size_t i = 0; i < all_verbs.size(); ++i) {
        phon[i] = prepare_rhyme_word(all_verbs[i].verb);
    }

    // Перебираем пары (i < j) и добавляем без дублей
    for (size_t i = 0; i < all_verbs.size(); ++i) {
        for (size_t j = i + 1; j < all_verbs.size(); ++j) {
            double sim = compare_rhyme_words(phon[i], phon[j]);
            if (sim < min_similarity) {
                continue;
            }

            uint64_t n1 = all_verbs[i].num;
            uint64_t n2 = all_verbs[j].num;
            string w1 = all_verbs[i].verb;
            string w2 = all_verbs[j].verb;

            // Нормализованный ключ для проверки дубля
            uint64_t kn1 = n1;
            uint64_t kn2 = n2;
            if (kn1 > kn2) {
                uint64_t t = kn1;
                kn1 = kn2;
                kn2 = t;
            }
            string kw1 = w1;
            string kw2 = w2;
            if (kw1 > kw2) {
                string t = kw1;
                kw1 = kw2;
                kw2 = t;
            }

            bool dup = is_duplicate(result, kn1, kn2, kw1, kw2);
            if (dup) {
                continue;
            }

            VerbStruct vs;
            vs.verb1 = w1;
            vs.verb2 = w2;
            vs.num_verb1 = n1;
            vs.num_verb2 = n2;
            result.push_back(vs);
        }
    }
    return result;
}
