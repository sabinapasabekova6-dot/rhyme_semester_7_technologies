#include "IdentVerbs.h"
#include "MorphRules.h"
#include <cctype>
#include <algorithm>
#include <utility>
#include <string_view>

using std::string_view, std::move, std::string;

// Функция ищет самое длинное совпадающее окончание короче слова.
// При равной длине выбирает правило с большим весом
// Параметры:
//     word - слово, в котором ищем окончание
//     table - таблица взвешенных окончаний
//     best - текущий лучший результат (для последовательного вызова
//            по нескольким таблицам, при первом вызове - nullptr)
// Возвращаемое значение:
//     Указатель на лучшее правило, либо best, если его не нашлось лучше
const MorphemeRule* try_rule_table(string_view word,
								const vector<MorphemeRule>& table,
								const MorphemeRule* best) {
	size_t word_s = word.size();
	for (const MorphemeRule& rule : table) {
		size_t rule_s = rule.text.size();
		if (word_s <= rule_s) continue; // слово не длиннее правила
		if (word.compare(word_s - rule_s, rule_s, rule.text) != 0) continue; // не совпало
		if (!best
			|| rule_s > best->text.size()
			|| (rule_s == best->text.size() && rule.score > best->score)) {
			best = &rule;
		}
	}
	return best;
}

// Функция проверяет, есть ли точное совпадение слова с элементом списка
// Параметры:
//     word - проверяемое слово
//     words - список слов
// Возвращаемое значение:
//     true - слово есть в списке
//     false - слова в списке нет
bool is_in_word_list(string_view word, const vector<string>& words) {
	for (const string& w : words)
		if (word == w) return true;
	return false;
}

// Функция проверяет, оканчивается ли слово на заданный суффикс
// и остаётся ли после его отделения непустая основа
// Параметры:
//     word - проверяемое слово
//     suf - искомый суффикс
// Возвращаемое значение:
//     true - word длиннее suf и последние suf.size() байт word совпадают с suf
//     false - иначе
bool ends_with(string_view word, string_view suf) {
	if (word.size() <= suf.size()) return false; // слово не длиннее суффикса
	return word.compare(word.size() - suf.size(), suf.size(), suf) == 0;
}

// Функция ищет именной суффикс перед падежной флексией или на конце слова,
// чтобы исключить именные формы
// Параметры:
//     word - проверяемое слово
//     suffixes - список именных суффиксов
// Возвращаемое значение:
//     true - найден именной суффикс
//     false - совпадений нет
bool has_nominal_suffix(string_view word, const vector<string>& suffixes) {
    const string_view flexions[] = {
        "", "а", "я", "у", "ю", "е", "и", "ы", "о",
        "ом", "ем", "ам", "ям", "ах", "ях", "ов", "ев", "ей", "ами", "ями"
    };
    for (string_view flexion : flexions) {
        if (!flexion.empty() && !ends_with(word, flexion)) continue;
        string_view stem = word;
        stem.remove_suffix(flexion.size());
        for (const string& suffix : suffixes) {
            if (ends_with(stem, suffix)) return true;
        }
    }
    return false;
}

// Функция проверяет суффиксы слова, чтобы исключить деепричастия и причастия
// Параметры:
//     word - проверяемое слово без возвратного постфикса
//     gerunds - список суффиксов деепричастий
//     participles - список суффиксов причастий
// Возвращаемое значение:
//     true - слово заканчивается одним из суффиксов и длиннее его
//     false - иначе
bool is_participle(string_view word, const vector<string>& gerunds, const vector<string>& participles) {
	for (const string& s : gerunds) 
		if (ends_with(word, s)) return true;
	for (const string& s : participles) 
		if (ends_with(word, s)) return true;
	return false;
}


// Функция разбивает предложение на слова и приводит их к нижнему регистру для анализа
// Параметры:
//     src - исходное предложение
IdentVerbs::IdentVerbs(const string& src) {
	parse_sentence(src);
	normalize();
}

// Функция ищет слово в списке частых глагольных форм со слабым окончанием
// или нестандартной основой
// Параметры:
//     word - проверяемое слово в нижнем регистре
// Возвращаемое значение:
//     true - слово есть в списке
//     false - слова в списке нет
bool is_known_verb(string_view word) {
    static const vector<string> known_verbs = {
        "идти", "везти", "могу", "может", "хочу", "хочет", "иду", "еду",
        "буду", "будет", "будут", "был", "была", "было", "были",
        "живу", "жду", "знаю", "вижу", "слышу", "помню", "сплю", "любит",
        "имел", "имела", "имело", "имели",
        "шёл", "шел", "шла", "шло", "шли", "бил", "лил",
        "дал", "дало", "несла", "нёсся", "несся", "ушёл", "ушел"
    };
	// проверяем наличие слова в списке
    bool found = is_in_word_list(word, known_verbs);
    return found;
}

// Функция оценивает слово без учёта соседних слов по весу совпавшего окончания,
// возвратному постфиксу, исключениям и суффиксам
// Параметры:
//     word - одно слово в UTF-8 без пробелов, регистр может быть любым
// Возвращаемое значение:
//     VerbInfo со словом в нижнем регистре и весом от 0 до 100.
//     Вес 0 означает отказ. Вес 5 ставится, в частности, при отсутствии
//     подходящего окончания или при неподходящем возвратном постфиксе
VerbInfo IdentVerbs::analysis_word(const string& word) {
    VerbInfo info{};
    info.verb = word;
    normalize_word(info.verb);
    // один раз за вызов получаем ссылку на общий словарь
    const MorphRules& rules = MorphRules::instance();

    // после проверки русских букв четыре байта соответствуют двум буквам
    if (!is_cyrillic_word(info.verb) || info.verb.size() < 4) return info;
    // проверяем наличие слова в чёрном списке
	if (is_in_word_list(info.verb, rules.blacklist)) return info;
	// если нашли в списке коротких глаголов со слабыми признаками
    if (is_known_verb(info.verb)) {
        info.score = 100;
        return info;
    }

    string_view sv = info.verb;
    string_view postfix;
	// если есть постфикс, снимаем его перед проверкой окончания
    if (ends_with(sv, "ся") || ends_with(sv, "сь")) {
        postfix = sv.substr(sv.size() - 4);
        sv.remove_suffix(postfix.size());
    }
	// проверяем суффиксы слов
    if (is_participle(sv, rules.gerundSuffixes, rules.participleSuffixes)) return info;

	// проверяем основные группы окончаний
    const MorphemeRule* best_ending = try_rule_table(sv, rules.endingsInfinitive, nullptr);
    best_ending = try_rule_table(sv, rules.endingsPast, best_ending);
    best_ending = try_rule_table(sv, rules.endingsPresent, best_ending);
    best_ending = try_rule_table(sv, rules.endingsImperative, best_ending);

	// если не нашли
    if (!best_ending) {
        info.score = 5;
        return info;
    }
	// ищем суффиксы, характерные для неглагольных форм
    if (postfix.empty() && has_nominal_suffix(sv, rules.suffixesNominal)) return info;
	// сохраняем вес лучшего совпавшего окончания
    info.score = best_ending->score;
	// если постфикс есть
    if (!postfix.empty()) {
        const string_view vowels[] = {"а", "е", "ё", "и", "о", "у", "ы", "э", "ю", "я"};
        string_view last = sv.substr(sv.size() - 2);
        bool after_vowel = false;
        for (string_view vowel : vowels) {
            if (last == vowel) after_vowel = true;
        }
		// если перед -сь гласная или перед -ся негласная
        if (after_vowel == (postfix == "сь")) {
			// уточняем окончание по группе возвратных окончаний
            const MorphemeRule* reflexive = try_rule_table(info.verb, rules.endingsReflexive, nullptr);
            if (reflexive && reflexive->text.size() > postfix.size()) {
                info.score = std::max(info.score, reflexive->score);
            }
        } else {
            info.score = 5;
        }
    }
    return info;
}

// Функция анализирует слово и обнуляет его вес, если перед ним
// в той же группе слов стоит предлог
// Параметры:
//     index - индекс слова в разобранном предложении
// Возвращаемое значение:
//     VerbInfo с весом с учётом позиции слова
VerbInfo IdentVerbs::analysis_word_at(size_t index) {
	// сначала анализируем одно слово без контекста
    VerbInfo info = analysis_word(sentence_[index]);
	// пропускаем проверку предлога при нулевом весе и в начале предложения или группы
    if (info.score == 0 || index == 0 || phrase_start_[index]) return info;

    // предлог помогает распознать падежную форму в сочетаниях вроде «до начала»
    const string_view prepositions[] = {
        "с", "со", "над", "под", "подо", "пред", "перед", "передо", "за", "между",
        "в", "во", "на", "о", "об", "обо", "при", "по", "до", "из", "изо", "от", "ото",
        "без", "безо", "для", "к", "ко", "через", "сквозь", "у"
    };
    for (string_view preposition : prepositions) {
        if (sentence_[index - 1] == preposition) {
            info.score = 0;
            break;
        }
    }
    return info;
}

// Функция анализирует слова предложения и отбирает глаголы по порогу веса
// Параметры:
//     min_score - включительный порог веса (по умолчанию 50)
// Возвращаемое значение:
//     Вектор записей VerbInfo с ненулевым весом не ниже min_score
vector<VerbInfo> IdentVerbs::ident_verbs(uint8_t min_score) {
	vector<VerbInfo> out;
	for (size_t i = 0; i < sentence_.size(); ++i) {
		// анализируем каждое слово предложения
		VerbInfo info = analysis_word_at(i);
		// нулевой вес означает отказ. Такое слово пропускаем даже при пороге 0
		if (info.score > 0 && info.score >= min_score){
			out.push_back(move(info));
		}
	}
	return out;
}	

// Функция проверяет, является ли переданный байт пробельным символом,
// знаком пунктуации или специальным символом, разделяющим слова
// Параметры:
//     ch - проверяемый байт
// Возвращаемое значение:
//     true - байт считается разделителем
//     false - иначе
bool IdentVerbs::is_separator(unsigned char ch) {
	// здесь проверяем только однобайтовые разделители ASCII
	if(ch >= 128) return false;
	if (isspace(ch)) return true;
	string_view symbols = ".,;:!?\"()[]{}<>/\\|*&^%#@$~";
	// приведение к char допустимо, интересующие буквы с >=128 а символы < 128
	bool flag = (symbols.find(static_cast<char>(ch)) != string_view::npos);
	// npos означает, что символ в списке не найден
	return flag;
}

// Функция разбивает переданное предложение по разделителям на слова
// и отмечает начало групп слов для дальнейшего разбора
// Параметры:
//     src - исходное предложение
void IdentVerbs::parse_sentence(const string& src){
	string current; // промежуточная строка для "накопления" букв слова
	bool phrase_start = true;
	for (size_t i = 0; i < src.size(); ++i){
		unsigned char c = static_cast<unsigned char>(src[i]);
		if (is_separator(c)){
			if (!current.empty()){
				sentence_.push_back(current); // кладем слово в массив
				current.clear(); // очищаем для нового слова
			}
			if (!isspace(c)) phrase_start = true;
			continue;
		}
		// неразрывный пробел кодируется байтами C2 A0, узкий — E2 80 AF
		if (c == 0xC2 || c == 0xE2) {
			if (!current.empty()) {
				sentence_.push_back(current);
				current.clear();
			}
			// неразрывные пробелы разделяют слова внутри одной группы
			if (src.compare(i, 2, "\u00A0") != 0 && src.compare(i, 3, "\u202F") != 0) {
				phrase_start = true;
			}
			i = i + 1;
			// пропускаем байты продолжения текущего символа
			while (i < src.size() && (static_cast<unsigned char>(src[i]) & 0xC0) == 0x80) {
				i = i + 1;
			}
			i = i - 1;
			continue;
		}
		if (c == '-' || c == '\'' || c == '`'){
			bool has_prev = !current.empty();
			bool has_next = (i + 1 < src.size()) && !is_separator(static_cast<unsigned char>(src[i + 1]));
			// сохраняем знак внутри слова, если с обеих сторон есть его части
			if (has_prev && has_next) {
				current += static_cast<char>(c);
				continue;
			} else {
				if (!current.empty()) {
					sentence_.push_back(current);
					current.clear();
				}
				phrase_start = true;
				continue;
			}
		}
		if (current.empty()) {
			// массив флагов для слов (начинает ли слово подпредложение)
			phrase_start_.push_back(phrase_start);
			// например первое слово после (,) true, остальные false
			phrase_start = false;
		}
		current += static_cast<char>(c);
	}
	if (!current.empty()){
		sentence_.push_back(current);
	}
}

// Функция приводит русские и английские буквы одного слова к нижнему регистру для анализа
// Параметры:
//     word - изменяемая строка в UTF-8
void IdentVerbs::normalize_word(string& word) {
	// для ASCII меняем один байт, для русских букв проверяем два байта UTF-8
	size_t i = 0;
	while (i < word.size()) {
		unsigned char c = static_cast<unsigned char>(word[i]);
		if (c < 128) {
			if (c >= 'A' && c <= 'Z') word[i] = static_cast<char>(c + 0x20);
			++i;
		} else if (c == 0xD0 && i + 1 < word.size()) {
			// диапазон А..Я кодируется байтами D0 90..AF
			// диапазон а..я кодируется от D0 B0 до D1 8F
			// букву Ё переводим из D0 81 в D1 91
			unsigned char b = static_cast<unsigned char>(word[i + 1]);
			if (b >= 0x90 && b <= 0x9F) {  // диапазон А..П
				word[i + 1] = static_cast<char>(b + 0x20);
			} else if (b >= 0xA0 && b <= 0xAF) {    // диапазон Р..Я
				word[i]     = static_cast<char>(0xD1);
				word[i + 1] = static_cast<char>(b - 0x20);
			} else if (b == 0x81) {   // буква Ё
				word[i]     = static_cast<char>(0xD1);
				word[i + 1] = static_cast<char>(0x91);
			}
			i += 2;
		} else {
			++i; // прочие многобайтовые символы - не трогаем
		}
	}
}

// Функция приводит все слова предложения к нижнему регистру для анализа
void IdentVerbs::normalize() {
	for (string& w : sentence_) normalize_word(w);
}

// Функция проверяет по байтам, что слово состоит только из русских букв в UTF-8,
// чтобы допустить его к морфологическому анализу
// Параметры:
//     w - проверяемая строка, допускается любой регистр
// Возвращаемое значение:
//     true - непустое слово из русских букв
//     false - иначе
bool IdentVerbs::is_cyrillic_word(const string& w) {
    if (w.empty()) return false;
    size_t i = 0;
    while (i < w.size()) {
        // русская буква в UTF-8 занимает два байта. Одиночного байта недостаточно
        if (i + 1 >= w.size()) return false;
        unsigned char first = static_cast<unsigned char>(w[i]);
        unsigned char second = static_cast<unsigned char>(w[i + 1]);

        // сочетания D0 90..BF охватывают А..Я и а..п, D1 80..8F — р..я
        // буквы Ё и ё расположены отдельно от основных диапазонов алфавита
        bool first_range = first == 0xD0 && second >= 0x90 && second <= 0xBF;
        bool second_range = first == 0xD1 && second >= 0x80 && second <= 0x8F;
        bool letter_yo = (first == 0xD0 && second == 0x81)
                      || (first == 0xD1 && second == 0x91);
        if (!first_range && !second_range && !letter_yo) return false;
        i += 2;
    }
    return true;
}
