#include "IdentVerbs.h"
#include "MorphRules.h"
#include <cctype>
#include <algorithm>
#include <utility>
#include <string_view>

using std::string_view, std::move, std::string;

// Функция ищет самое длинное (а при равной длине - с большим весом) окончание,
// которым заканчивается слово, оставляя хотя бы один байт основы
// Параметры:
//     word - слово, в котором ищем окончание или суффикс
//     table - таблица правил (окончания или суффиксы)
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

// Функция проверяет точное совпадение слова с элементом списка, чтобы найти исключения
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
// чтобы отсеять именные формы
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

struct VerbForm {
    string_view ending;
    const MorphemeRule* weight = nullptr;
    bool takes_suffix = false;
};

// Функция определяет границу формы по самому длинному типовому окончанию
// и обновляет лучший разбор по длине и весу совпавшего частотного хвоста.
// Частотный хвост может захватывать часть основы (например, "кали")
// Параметры:
//     word - проверяемое слово без возвратного постфикса
//     forms - типовые окончания глагольной формы
//     weights - взвешенные хвосты глагольной формы
//     takes_suffix - признак того, что для формы ищется глагольный суффикс
//     best - текущий лучший разбор, обновляется при более сильном совпадении
void match_verb_form(string_view word, const vector<string>& forms,
                     const vector<MorphemeRule>& weights,
                     bool takes_suffix, VerbForm& best) {
    string_view ending;
	// перебираем окончания и ищем есть ли окончание длиннее того что уже определено
    for (const string& form : forms) {
        if (form.size() > ending.size() && ends_with(word, form)) ending = form;
    }
    if (ending.empty()) return;
	// ищем в таблице самый длинный хвост
    const MorphemeRule* weight = try_rule_table(word, weights, nullptr);
	// выходим если правила не найдено
    if (!weight || weight->text.size() < ending.size()) return;
	// уже сохранен вариант более длинного хвоста
    if (best.weight && weight->text.size() < best.weight->text.size()) return;
	// хвосты одинаковой длины, но вес нового правила меньше или равен
    if (best.weight && weight->text.size() == best.weight->text.size()
        && weight->score <= best.weight->score) return;

    best.ending = ending;
    best.weight = weight;
	// сохраняем флаг для следующего шага разбора, 
    best.takes_suffix = takes_suffix;
}

// Функция проверяет суффиксы слова, чтобы отсеять деепричастия и причастия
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

// Функция анализирует одно слово по окончаниям, суффиксам и спискам исключений,
// чтобы оценить, является ли оно глаголом
// Параметры:
//     word - одно слово в UTF-8, регистр может быть любым
// Возвращаемое значение:
//     VerbInfo со словом в нижнем регистре, предполагаемой основой, окончанием
//     и весом от 0 до 100. Нулевой вес означает отказ, 5 может означать,
//     что подходящая форма не найдена
VerbInfo IdentVerbs::analysis_word(const string& word) {
    // Нормализация нужна и при прямом вызове, без создания IdentVerbs.
    string normalized_word = word;
    normalize_word(normalized_word);
    // Один раз за вызов получаем ссылку на общий словарь.
    const MorphRules& rules = MorphRules::instance();

    VerbInfo info{};
    info.verb = normalized_word;

    // После проверки русских букв четыре байта соответствуют двум буквам.
    if (!is_cyrillic_word(normalized_word) || normalized_word.size() < 4) {
        info.score = 0;
        return info;
    }

    if (is_in_word_list(normalized_word, rules.blacklist)) return info;

    string_view sv = normalized_word;
    // Частые формы со слабым окончанием или нестандартной основой.
    // Омонимы «пила», «стали», «печь» требуют контекста.
    const string_view known_verbs[] = {
        "идти", "везти", "могу", "может", "хочу", "хочет", "иду", "еду",
        "буду", "будет", "будут", "был", "была", "было", "были",
        "живу", "жду", "знаю", "вижу", "слышу", "помню", "сплю", "любит",
        "имел", "имела", "имело", "имели",
        "шёл", "шел", "шла", "шло", "шли", "бил", "лил",
        "дал", "дало", "несла", "нёсся", "несся", "ушёл", "ушел"
    };
    bool known_verb = false;
    for (string_view known : known_verbs) {
        if (sv == known) {
            known_verb = true;
            break;
        }
    }

    string_view postfix;
    if (ends_with(sv, "ся") || ends_with(sv, "сь")) {
        postfix = sv.substr(sv.size() - 4);
        sv.remove_suffix(postfix.size());
    }

    if (!known_verb && is_participle(sv, rules.gerundSuffixes, rules.participleSuffixes)) {
        return info;
    }

    VerbForm form;
    match_verb_form(sv, rules.formsInfinitive, rules.endingsInfinitive, true, form);
    match_verb_form(sv, rules.formsPast, rules.endingsPast, true, form);
    match_verb_form(sv, rules.formsPresent, rules.endingsPresent, false, form);
    match_verb_form(sv, rules.formsImperative, rules.endingsImperative, false, form);

    if (!form.weight) {
        info.score = 5;
        if (known_verb) {
            info.stem = sv;
            info.ending = postfix;
            info.score = 100;
        }
        return info;
    }

    uint32_t total_score = form.weight->score;
    if (!postfix.empty()) {
        // «ся» присоединяется после согласной, «сь» — после гласной.
        // Подтверждение из таблицы возвратных форм учитываем только
        // при наличии подходящей формы перед постфиксом.
        const string_view vowels[] = {"а", "е", "ё", "и", "о", "у", "ы", "э", "ю", "я"};
        string_view last = sv.substr(sv.size() - 2);
        bool after_vowel = false;
        for (string_view vowel : vowels) {
            if (last == vowel) after_vowel = true;
        }
        if (after_vowel == (postfix == "сь")) {
            const MorphemeRule* reflexive = try_rule_table(normalized_word, rules.endingsReflexive, nullptr);
            if (reflexive && reflexive->text.size() > postfix.size()) {
                total_score = std::max<uint32_t>(total_score, reflexive->score);
            }
        } else {
            total_score = 5;
        }
    } else if (!known_verb && has_nominal_suffix(sv, rules.suffixesNominal)) {
        return info;
    }

    string_view stem = sv;
    stem.remove_suffix(form.ending.size());
    if (form.takes_suffix) {
        const MorphemeRule* suffix = try_rule_table(stem, rules.suffixesVerbal, nullptr);
        if (suffix) {
            stem.remove_suffix(suffix->text.size());
            total_score += suffix->score;
        } else if (form.ending == "ть" && postfix.empty() && stem.size() > 2) {
            // В продуктивных инфинитивах сохраняем тематическую гласную
            // в хвосте. Она уже учтена в частотном весе.
            string_view vowel = stem.substr(stem.size() - 2);
            if (vowel == "а" || vowel == "я" || vowel == "е" || vowel == "и") {
                stem.remove_suffix(vowel.size());
            }
        }
    }

    info.stem = stem;
    info.ending = normalized_word.substr(stem.size());
    if (known_verb) total_score = 100;
    info.score = static_cast<uint8_t>(std::min<uint32_t>(total_score, 100u));
    return info;
}

// Функция дополняет разбор слова проверкой его положения в предложении,
// чтобы отсеять неглагольные формы после предлога
// Параметры:
//     index - индекс слова в разобранном предложении
// Возвращаемое значение:
//     VerbInfo с номером предложения и весом с учётом позиции слова
VerbInfo IdentVerbs::analysis_word_at(size_t index) {
    VerbInfo info = analysis_word(sentence_[index]);
    info.num = num_;
    if (info.score == 0 || index == 0 || phrase_start_[index]) return info;

    // Предлог помогает распознать падежные формы в сочетаниях
    // «с корнем», «над уровнем» и «до начала».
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

// Функция анализирует все слова предложения и собирает статистику по каждому слову
// Возвращаемое значение:
//     Вектор записей VerbInfo в порядке слов предложения
vector<VerbInfo> IdentVerbs::analysis_all_words() {
	vector<VerbInfo> out;
	for (size_t i = 0; i < sentence_.size(); ++i) {
		out.push_back(analysis_word_at(i));
	}
	return out;
}

// Функция анализирует слова предложения и отбирает глаголы по порогу веса
// Параметры:
//     min_score - включительный порог веса (по умолчанию 50)
// Возвращаемое значение:
//     Вектор записей VerbInfo с ненулевым весом не ниже min_score
vector<VerbInfo> IdentVerbs::ident_verbs(uint8_t min_score) {
	vector<VerbInfo> out;
	for (size_t i = 0; i < sentence_.size(); ++i) {
		VerbInfo info = analysis_word_at(i);
		// Нулевой вес означает отказ: такой результат не включаем даже при пороге 0.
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
	// все символы лежат в диапазоне значений <128, поэтому все что больше нас не интересует
	if(ch >= 128) return false;
	if (isspace(ch)) return true;
	string_view symbols = ".,;:!?\"()[]{}<>/\\|*&^%#@$~";
	// приведение к char допустимо, интересующие буквы с >=128 а символы < 128
	bool flag = (symbols.find(static_cast<char>(ch)) != string_view::npos);
	// npos максимально возможное значение для size_t 
	// как некое спец значение для идентификации значения "не найдено" 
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
		if (c == 0xC2 || c == 0xE2) {
			if (!current.empty()) {
				sentence_.push_back(current);
				current.clear();
			}
			// Неразрывные пробелы разделяют слова внутри одной группы.
			if (src.compare(i, 2, "\u00A0") != 0 && src.compare(i, 3, "\u202F") != 0) {
				phrase_start = true;
			}
			i = i + 1;
			while (i < src.size() && (static_cast<unsigned char>(src[i]) & 0xC0) == 0x80) {
				i = i + 1;
			}
			i = i - 1;
			continue;
		}
		if (c == '-' || c == '\'' || c == '`'){
			bool has_prev = !current.empty();
			bool has_next = (i + 1 < src.size()) && !is_separator(static_cast<unsigned char>(src[i + 1]));
			// если предыдущая часть слова есть и следующая часть не символ пунктуации 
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
			phrase_start_.push_back(phrase_start);
			phrase_start = false;
		}
		current += static_cast<char>(c);
	}
	if (!current.empty()){
		sentence_.push_back(current);
	}
}

// Функция извлекает и сохраняет номер предложения из первого элемента списка
// слов, если он состоит из цифр, и удаляет этот элемент из списка
void IdentVerbs::extract_sentence_num() {
    num_ = 0; // безопасное значение по умолчанию
    if (sentence_.empty()) return;

    const string& first = sentence_[0];
    if (first.empty()) return;

    uint64_t val = 0;
    for (char ch : first) {
        if (ch < '0' || ch > '9') return; // не число, значит оставляем 0, слово не трогаем
		val = val * 10 + static_cast<uint64_t>(ch - '0');
    }
    num_ = val;
    sentence_.erase(sentence_.begin());
    phrase_start_.erase(phrase_start_.begin());
}

// Функция приводит русские и английские буквы одного слова к нижнему регистру для анализа
// Параметры:
//     word - изменяемая строка в UTF-8
void IdentVerbs::normalize_word(string& word) {
	// ASCII - сдвиг; кириллица в UTF-8 идёт двумя байтами - сдвиг второго байта
	size_t i = 0;
	while (i < word.size()) {
		unsigned char c = static_cast<unsigned char>(word[i]);
		if (c < 128) {
			if (c >= 'A' && c <= 'Z') word[i] = static_cast<char>(c + 0x20);
			++i;
		} else if (c == 0xD0 && i + 1 < word.size()) {
			// U+0410...U+042F -> D0 90...D0 AF (А...Я)
			// U+0430...U+044F -> D0 B0...D1 8F (а...я)
			// U+0401 (Ё) D0 81 -> U+0451 (ё) D1 91
			unsigned char b = static_cast<unsigned char>(word[i + 1]);
			if (b >= 0x90 && b <= 0x9F) {  // А..П
				word[i + 1] = static_cast<char>(b + 0x20);
			} else if (b >= 0xA0 && b <= 0xAF) {    // Р..Я
				word[i]     = static_cast<char>(0xD1);
				word[i + 1] = static_cast<char>(b - 0x20);
			} else if (b == 0x81) {   // Ё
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
        // Каждая русская буква занимает два байта; одиночного байта недостаточно.
        if (i + 1 >= w.size()) return false;
        unsigned char first = static_cast<unsigned char>(w[i]);
        unsigned char second = static_cast<unsigned char>(w[i + 1]);

        // D0 90..BF: А..Я и а..п; D1 80..8F: р..я.
        // Ё и ё расположены отдельно от основных диапазонов алфавита.
        bool first_range = first == 0xD0 && second >= 0x90 && second <= 0xBF;
        bool second_range = first == 0xD1 && second >= 0x80 && second <= 0x8F;
        bool letter_yo = (first == 0xD0 && second == 0x81)
                      || (first == 0xD1 && second == 0x91);
        if (!first_range && !second_range && !letter_yo) return false;
        i += 2;
    }
    return true;
}
