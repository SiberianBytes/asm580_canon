// asm580.cpp
// i8080 Assembler with macros and conditional compilation
// Компиляция: g++ -std=c++11 asm580.cpp -o asm580

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <algorithm>
#include <iomanip>
#include <cctype>
#include <regex>
#include <stack>
#include <deque>
#include <cstdlib>
#include <cstring>

using namespace std;

// ----------------------------------------------------------------------
// Препроцессор (макросы, #define, #ifdef, #if, #else, #elif, #endif)
// ----------------------------------------------------------------------

struct Macro {
    string name;
    vector<string> params;   // имена параметров (пусто для object-like макросов)
    string body;
    bool isFunctionLike;     // true для макросов с параметрами
};

struct IfState {
    bool active;        // активна ли текущая ветка
    bool satisfied;     // была ли уже выполнена какая-то ветка в этом блоке
    int line;           // номер строки для отладки
};

static const int MAX_INCLUDE_DEPTH = 16;

class MacroProcessor {
public:
    MacroProcessor() : skipping(false), currentLine(0), currentFile_("") {}

    // Обработка входного файла, запись результата в выходной
    bool process(const string& inputFile, const string& outputFile, string& error,
                const vector<string>& includePaths = vector<string>()) {
        includePaths_ = includePaths;
        currentFile_ = inputFile;
        currentLine = 0;
        lastEmittedFile_.clear();
        lastEmittedLine_ = 0;
        includeDepth_ = 0;
        macros.clear();
        pragmaOnceIncluded_.clear();
        ifStack = stack<IfState>();

        ifstream in(inputFile);
        if (!in) {
            error = "Cannot open input file: " + inputFile;
            return false;
        }
        ofstream out(outputFile);
        if (!out) {
            error = "Cannot create output file: " + outputFile;
            return false;
        }

        bool ok = processStream(in, inputFile, 0, out, error);
        in.close();
        if (!ok) return false;
        if (!ifStack.empty()) {
            error = "Unterminated #if block";
            return false;
        }
        return true;
    }

private:
    bool processStream(ifstream& in, const string& filename, int startLine,
                      ofstream& out, string& error) {
        string line;
        currentFile_ = filename;
        currentLine = startLine;
        while (getline(in, line)) {
            currentLine++;
            size_t commentPos = line.find(';');
            if (commentPos != string::npos) {
                line = line.substr(0, commentPos);
            }

            if (isDirective(line)) {
                if (!handleDirective(line, out, error, filename, currentLine))
                    return false;
            } else {
                if (!skipping) {
                    emitLineDirective(out);
                    string expanded = expandMacros(line);
                    out << expanded << endl;
                }
            }
        }
        return true;
    }

    void emitLineDirective(ofstream& out) {
        if (currentFile_ != lastEmittedFile_ || currentLine != lastEmittedLine_) {
            out << "#line " << currentLine << " \"" << currentFile_ << "\"" << endl;
            lastEmittedFile_ = currentFile_;
            lastEmittedLine_ = currentLine;
        }
    }

    bool resolveIncludePath(const string& includeArg, bool angleBrackets,
                           const string& currentFilePath, string& resolved, string& error) {
        string path = includeArg;
        if (path.size() >= 2 && path.front() == '"' && path.back() == '"')
            path = path.substr(1, path.size() - 2);
        else if (path.size() >= 2 && path.front() == '<' && path.back() == '>')
            path = path.substr(1, path.size() - 2);

        if (!angleBrackets) {
            size_t slash = currentFilePath.find_last_of("/\\");
            string baseDir = (slash != string::npos) ? currentFilePath.substr(0, slash + 1) : "";
            string tryPath = baseDir + path;
            ifstream t(tryPath);
            if (t) { t.close(); resolved = tryPath; return true; }
        }
        for (const string& dir : includePaths_) {
            string tryPath = dir;
            if (!tryPath.empty() && tryPath.back() != '/' && tryPath.back() != '\\')
                tryPath += '/';
            tryPath += path;
            ifstream t(tryPath);
            if (t) { t.close(); resolved = tryPath; return true; }
        }
        error = "Cannot open include file: " + path + " (from " + currentFilePath + ")";
        return false;
    }

    map<string, Macro> macros;
    stack<IfState> ifStack;
    bool skipping;
    int currentLine;
    string currentFile_;
    string lastEmittedFile_;
    int lastEmittedLine_;
    vector<string> includePaths_;
    int includeDepth_;
    set<string> pragmaOnceIncluded_;

    // Проверка, является ли строка директивой препроцессора
    bool isDirective(const string& line) {
        string trimmed = line;
        trimmed.erase(0, trimmed.find_first_not_of(" \t"));
        return !trimmed.empty() && trimmed[0] == '#';
    }

    // Разбиение строки на токены (учитывая кавычки и скобки)
    vector<string> tokenize(const string& line) {
        vector<string> tokens;
        string token;
        bool inQuotes = false;
        char quoteChar = 0;
        for (size_t i = 0; i < line.length(); i++) {
            char c = line[i];
            if (c == '"' || c == '\'') {
                if (!inQuotes) {
                    inQuotes = true;
                    quoteChar = c;
                    if (!token.empty()) {
                        tokens.push_back(token);
                        token.clear();
                    }
                    token += c;
                } else if (c == quoteChar) {
                    inQuotes = false;
                    token += c;
                    tokens.push_back(token);
                    token.clear();
                } else {
                    token += c;
                }
            } else if (inQuotes) {
                token += c;
            } else if (c == '(' || c == ')' || c == ',' || c == '+' || c == '-' ||
                       c == '*' || c == '/' || c == '=' || c == '!' || c == '<' || c == '>' ||
                       c == '&' || c == '|') {
                if (!token.empty()) {
                    tokens.push_back(token);
                    token.clear();
                }
                tokens.push_back(string(1, c));
            } else if (isspace(c)) {
                if (!token.empty()) {
                    tokens.push_back(token);
                    token.clear();
                }
            } else {
                token += c;
            }
        }
        if (!token.empty()) {
            tokens.push_back(token);
        }
        return tokens;
    }

    // Обработка директивы
    bool handleDirective(const string& line, ofstream& out, string& error,
                        const string& currentFilename, int currentLineNum) {
        vector<string> tokens = tokenize(line);
        if (tokens.empty()) return true;

        string directive = tokens[0];
        if (directive == "#" && tokens.size() >= 2)
            directive = tokens[1];
        else if (!directive.empty() && directive[0] == '#')
            directive = directive.substr(1);

        if (directive == "pragma") {
            string what = (tokens[0] == "#" && tokens.size() >= 3) ? tokens[2]
                        : (tokens.size() >= 2) ? tokens[1] : "";
            string low = what;
            for (char& c : low) c = (char)tolower((unsigned char)c);
            if (low == "once") {
                pragmaOnceIncluded_.insert(currentFilename);
                return true;
            }
            error = currentFilename + ":" + to_string(currentLineNum) + ": unknown #pragma " + what;
            return false;
        }
        if (directive == "include") {
            if (tokens.size() < 2) {
                error = currentFilename + ":" + to_string(currentLineNum) + ": #include requires a filename";
                return false;
            }
            string arg = tokens[1];
            bool angle = (arg.size() >= 2 && arg[0] == '<' && arg.back() == '>');
            string resolved;
            if (!resolveIncludePath(arg, angle, currentFilename, resolved, error)) {
                error = currentFilename + ":" + to_string(currentLineNum) + ": " + error;
                return false;
            }
            if (pragmaOnceIncluded_.count(resolved))
                return true;
            ifstream inc(resolved);
            if (!inc) {
                error = currentFilename + ":" + to_string(currentLineNum) + ": Cannot open: " + resolved;
                return false;
            }
            if (includeDepth_ >= MAX_INCLUDE_DEPTH) {
                error = currentFilename + ":" + to_string(currentLineNum) + ": #include nesting too deep";
                inc.close();
                return false;
            }
            includeDepth_++;
            bool ok = processStream(inc, resolved, 0, out, error);
            inc.close();
            includeDepth_--;
            return ok;
        }
        if (directive == "define") {
            return handleDefine(tokens, error);
        } else if (directive == "undef") {
            return handleUndef(tokens, error);
        } else if (directive == "ifdef") {
            return handleIfdef(tokens, false, error);
        } else if (directive == "ifndef") {
            return handleIfdef(tokens, true, error);
        } else if (directive == "if") {
            return handleIf(tokens, error);
        } else if (directive == "else") {
            return handleElse(error);
        } else if (directive == "elif") {
            return handleElif(tokens, error);
        } else if (directive == "endif") {
            return handleEndif(error);
        } else {
            error = "Unknown preprocessor directive: " + directive;
            return false;
        }
    }

    // Обработка #define
    bool handleDefine(const vector<string>& tokens, string& error) {
        if (tokens.size() < 2) {
            error = "#define requires a name";
            return false;
        }

        string nameToken = tokens[1];
        bool isFunction = false;
        vector<string> params;
        string macroName;

        // Проверяем, есть ли '(' в имени (макрос с параметрами)
        size_t parenPos = nameToken.find('(');
        if (parenPos != string::npos) {
            isFunction = true;
            macroName = nameToken.substr(0, parenPos);
            string paramList = nameToken.substr(parenPos + 1);
            size_t closeParen = paramList.find(')');
            if (closeParen == string::npos) {
                error = "Missing closing parenthesis in macro parameter list";
                return false;
            }
            paramList = paramList.substr(0, closeParen);
            // Разбиваем по запятым
            stringstream ss(paramList);
            string param;
            while (getline(ss, param, ',')) {
                param.erase(0, param.find_first_not_of(" \t"));
                param.erase(param.find_last_not_of(" \t") + 1);
                if (!param.empty())
                    params.push_back(param);
            }
        } else {
            macroName = nameToken;
        }

        // Тело макроса – остаток строки после имени
        // Восстанавливаем исходную строку из токенов, начиная с токена после имени
        // (проще собрать заново, но мы потеряем оригинальные пробелы)
        // Для простоты возьмём всё, что было после имени в исходной строке.
        // Мы не храним исходную строку, поэтому используем приближение.
        // Лучше было бы сохранить исходную строку, но для демо допустим.

        // Поскольку мы не сохраняем исходную строку, используем следующий метод:
        // Собираем все токены, начиная с индекса 2, и соединяем пробелами.
        string body;
        for (size_t i = 2; i < tokens.size(); ++i) {
            if (i > 2) body += " ";
            body += tokens[i];
        }

        Macro macro;
        macro.name = macroName;
        macro.params = params;
        macro.body = body;
        macro.isFunctionLike = isFunction;
        macros[macroName] = macro;
        return true;
    }

    bool handleUndef(const vector<string>& tokens, string& error) {
        if (tokens.size() < 2) {
            error = "#undef requires a name";
            return false;
        }
        string name = tokens[1];
        macros.erase(name);
        return true;
    }

    bool handleIfdef(const vector<string>& tokens, bool isIfndef, string& error) {
        if (tokens.size() < 2) {
            error = string(isIfndef ? "#ifndef" : "#ifdef") + " requires a name";
            return false;
        }
        string name = tokens[1];
        bool defined = (macros.find(name) != macros.end());
        bool condition = isIfndef ? !defined : defined;

        IfState state;
        state.active = !skipping && condition;
        state.satisfied = condition;
        state.line = currentLine;
        ifStack.push(state);
        skipping = skipping || !state.active;
        return true;
    }

    bool handleIf(const vector<string>& tokens, string& error) {
        // Выражение после #if – объединяем токены начиная с индекса 1
        string expr;
        for (size_t i = 1; i < tokens.size(); ++i) {
            if (i > 1) expr += " ";
            expr += tokens[i];
        }
        int result;
        if (!evaluateExpression(expr, result, error)) {
            return false;
        }
        bool condition = (result != 0);
        IfState state;
        state.active = !skipping && condition;
        state.satisfied = condition;
        state.line = currentLine;
        ifStack.push(state);
        skipping = skipping || !state.active;
        return true;
    }

    bool handleElse(string& error) {
        if (ifStack.empty()) {
            error = "#else without matching #if";
            return false;
        }
        IfState& top = ifStack.top();
        bool newActive = !skipping && !top.satisfied;
        top.satisfied = true;      // теперь какая-то ветка выполнена
        skipping = (skipping && !top.active) ? true : !newActive;
        top.active = newActive;
        return true;
    }

    bool handleElif(const vector<string>& tokens, string& error) {
        if (ifStack.empty()) {
            error = "#elif without matching #if";
            return false;
        }
        IfState& top = ifStack.top();
        if (top.satisfied) {
            // предыдущая ветка уже выполнена, эту пропускаем
            return true;
        }
        string expr;
        for (size_t i = 1; i < tokens.size(); ++i) {
            if (i > 1) expr += " ";
            expr += tokens[i];
        }
        int result;
        if (!evaluateExpression(expr, result, error)) {
            return false;
        }
        bool condition = (result != 0);
        bool newActive = !skipping && condition;
        if (newActive) {
            top.satisfied = true;
        }
        skipping = (skipping && !top.active) ? true : !newActive;
        top.active = newActive;
        return true;
    }

    bool handleEndif(string& error) {
        if (ifStack.empty()) {
            error = "#endif without matching #if";
            return false;
        }
        ifStack.pop();
        // Пересчитываем skipping по всему стеку
        skipping = false;
        stack<IfState> temp = ifStack; // копируем
        while (!temp.empty()) {
            IfState& s = temp.top();
            if (!s.active) {
                skipping = true;
                break;
            }
            temp.pop();
        }
        return true;
    }

    // Раскрытие макросов в строке (упрощённое)
    string expandMacros(const string& line) {
        string result;
        size_t i = 0;
        while (i < line.length()) {
            if (isalnum(line[i]) || line[i] == '_') {
                size_t start = i;
                while (i < line.length() && (isalnum(line[i]) || line[i] == '_')) i++;
                string ident = line.substr(start, i - start);
                auto it = macros.find(ident);
                if (it != macros.end()) {
                    Macro& macro = it->second;
                    if (macro.isFunctionLike) {
                        // Ищем '(' после имени
                        while (i < line.length() && isspace(line[i])) i++;
                        if (i < line.length() && line[i] == '(') {
                            i++; // пропускаем '('
                            // Собираем аргументы до соответствующей ')'
                            string args;
                            int parenLevel = 1;
                            while (i < line.length()) {
                                if (line[i] == '(') parenLevel++;
                                else if (line[i] == ')') {
                                    parenLevel--;
                                    if (parenLevel == 0) break;
                                }
                                args += line[i];
                                i++;
                            }
                            i++; // пропускаем ')'
                            // Разбиваем args на аргументы (простейший вариант)
                            vector<string> actualParams;
                            stringstream ss(args);
                            string arg;
                            while (getline(ss, arg, ',')) {
                                actualParams.push_back(arg);
                            }
                            // Подстановка параметров в тело макроса
                            string expandedBody = macro.body;
                            for (size_t p = 0; p < macro.params.size() && p < actualParams.size(); ++p) {
                                string placeholder = macro.params[p];
                                size_t pos = 0;
                                while ((pos = expandedBody.find(placeholder, pos)) != string::npos) {
                                    expandedBody.replace(pos, placeholder.length(), actualParams[p]);
                                    pos += actualParams[p].length();
                                }
                            }
                            result += expandedBody;
                        } else {
                            result += ident;
                        }
                    } else {
                        // object-like macro
                        result += macro.body;
                    }
                } else {
                    result += ident;
                }
            } else {
                result += line[i];
                i++;
            }
        }
        return result;
    }

    // Проверка, определён ли макрос (для выражений)
    bool isDefined(const string& name) {
        return macros.find(name) != macros.end();
    }

    // Получение числового значения макроса (для выражений)
    bool getMacroValue(const string& name, int& value) {
        auto it = macros.find(name);
        if (it != macros.end() && !it->second.isFunctionLike) {
            // Тело должно быть числом
            string body = it->second.body;
            char* end;
            long v = strtol(body.c_str(), &end, 0);
            if (*end == '\0') {
                value = v;
                return true;
            }
        }
        return false;
    }

    // Упрощённый парсер выражений для #if
    // Токенизация выражения для #if (без пробелов между токенами: "defined(X)&&1")
    vector<string> tokenizeExpr(const string& expr) {
        vector<string> tokens;
        size_t i = 0;
        while (i < expr.size()) {
            if (isspace((unsigned char)expr[i])) { i++; continue; }
            if (isdigit((unsigned char)expr[i]) || (expr[i] == '0' && i + 1 < expr.size() && (expr[i+1] == 'x' || expr[i+1] == 'X'))) {
                size_t start = i;
                if (expr[i] == '0' && i + 1 < expr.size() && (expr[i+1] == 'x' || expr[i+1] == 'X')) {
                    i += 2;
                    while (i < expr.size() && isxdigit((unsigned char)expr[i])) i++;
                } else {
                    while (i < expr.size() && isdigit((unsigned char)expr[i])) i++;
                }
                tokens.push_back(expr.substr(start, i - start));
                continue;
            }
            if (isalpha((unsigned char)expr[i]) || expr[i] == '_') {
                size_t start = i;
                while (i < expr.size() && (isalnum((unsigned char)expr[i]) || expr[i] == '_')) i++;
                tokens.push_back(expr.substr(start, i - start));
                continue;
            }
            if (i + 1 < expr.size()) {
                string two = expr.substr(i, 2);
                if (two == "==" || two == "!=" || two == "<=" || two == ">=" || two == "<<" || two == ">>" || two == "&&" || two == "||") {
                    tokens.push_back(two);
                    i += 2;
                    continue;
                }
            }
            if (expr[i] == '(' || expr[i] == ')' || expr[i] == '+' || expr[i] == '-' || expr[i] == '*' ||
                expr[i] == '/' || expr[i] == '%' || expr[i] == '&' || expr[i] == '|' || expr[i] == '^' ||
                expr[i] == '<' || expr[i] == '>' || expr[i] == '!') {
                tokens.push_back(string(1, expr[i]));
                i++;
                continue;
            }
            i++;
        }
        return tokens;
    }

    bool parseOr(const vector<string>& tok, size_t& pos, int& result, string& error) {
        if (!parseAnd(tok, pos, result, error)) return false;
        while (pos < tok.size() && tok[pos] == "||") {
            pos++;
            int r2;
            if (!parseAnd(tok, pos, r2, error)) return false;
            result = (result || r2) ? 1 : 0;
        }
        return true;
    }
    bool parseAnd(const vector<string>& tok, size_t& pos, int& result, string& error) {
        if (!parseBitOr(tok, pos, result, error)) return false;
        while (pos < tok.size() && tok[pos] == "&&") {
            pos++;
            int r2;
            if (!parseBitOr(tok, pos, r2, error)) return false;
            result = (result && r2) ? 1 : 0;
        }
        return true;
    }
    bool parseBitOr(const vector<string>& tok, size_t& pos, int& result, string& error) {
        if (!parseBitXor(tok, pos, result, error)) return false;
        while (pos < tok.size() && tok[pos] == "|") {
            pos++;
            int r2;
            if (!parseBitXor(tok, pos, r2, error)) return false;
            result = (result | r2) & 0xFFFF;
        }
        return true;
    }
    bool parseBitXor(const vector<string>& tok, size_t& pos, int& result, string& error) {
        if (!parseBitAnd(tok, pos, result, error)) return false;
        while (pos < tok.size() && tok[pos] == "^") {
            pos++;
            int r2;
            if (!parseBitAnd(tok, pos, r2, error)) return false;
            result = (result ^ r2) & 0xFFFF;
        }
        return true;
    }
    bool parseBitAnd(const vector<string>& tok, size_t& pos, int& result, string& error) {
        if (!parseEquality(tok, pos, result, error)) return false;
        while (pos < tok.size() && tok[pos] == "&") {
            pos++;
            int r2;
            if (!parseEquality(tok, pos, r2, error)) return false;
            result = (result & r2) & 0xFFFF;
        }
        return true;
    }
    bool parseEquality(const vector<string>& tok, size_t& pos, int& result, string& error) {
        if (!parseCompare(tok, pos, result, error)) return false;
        while (pos < tok.size() && (tok[pos] == "==" || tok[pos] == "!=")) {
            string op = tok[pos++];
            int r2;
            if (!parseCompare(tok, pos, r2, error)) return false;
            result = (op == "==") ? ((result == r2) ? 1 : 0) : ((result != r2) ? 1 : 0);
        }
        return true;
    }
    bool parseCompare(const vector<string>& tok, size_t& pos, int& result, string& error) {
        if (!parseShift(tok, pos, result, error)) return false;
        while (pos < tok.size() && (tok[pos] == "<" || tok[pos] == ">" || tok[pos] == "<=" || tok[pos] == ">=")) {
            string op = tok[pos++];
            int r2;
            if (!parseShift(tok, pos, r2, error)) return false;
            if (op == "<") result = (result < r2) ? 1 : 0;
            else if (op == ">") result = (result > r2) ? 1 : 0;
            else if (op == "<=") result = (result <= r2) ? 1 : 0;
            else result = (result >= r2) ? 1 : 0;
        }
        return true;
    }
    bool parseShift(const vector<string>& tok, size_t& pos, int& result, string& error) {
        if (!parseAdd(tok, pos, result, error)) return false;
        while (pos < tok.size() && (tok[pos] == "<<" || tok[pos] == ">>")) {
            string op = tok[pos++];
            int r2;
            if (!parseAdd(tok, pos, r2, error)) return false;
            result = (op == "<<") ? ((result << r2) & 0xFFFF) : ((result >> r2) & 0xFFFF);
        }
        return true;
    }
    bool parseAdd(const vector<string>& tok, size_t& pos, int& result, string& error) {
        if (!parseMul(tok, pos, result, error)) return false;
        while (pos < tok.size() && (tok[pos] == "+" || tok[pos] == "-")) {
            string op = tok[pos++];
            int r2;
            if (!parseMul(tok, pos, r2, error)) return false;
            result = (op == "+") ? ((result + r2) & 0xFFFF) : ((result - r2) & 0xFFFF);
        }
        return true;
    }
    bool parseMul(const vector<string>& tok, size_t& pos, int& result, string& error) {
        if (!parseUnary(tok, pos, result, error)) return false;
        while (pos < tok.size() && (tok[pos] == "*" || tok[pos] == "/" || tok[pos] == "%")) {
            string op = tok[pos++];
            int r2;
            if (!parseUnary(tok, pos, r2, error)) return false;
            if (op == "*") result = (result * r2) & 0xFFFF;
            else if (op == "/") result = (r2 == 0) ? 0 : (result / r2);
            else result = (r2 == 0) ? 0 : (result % r2);
        }
        return true;
    }
    bool parseUnary(const vector<string>& tok, size_t& pos, int& result, string& error) {
        if (pos >= tok.size()) { error = "Unexpected end of expression"; return false; }
        if (tok[pos] == "!") {
            pos++;
            if (!parseUnary(tok, pos, result, error)) return false;
            result = result ? 0 : 1;
            return true;
        }
        if (tok[pos] == "-") {
            pos++;
            if (!parseUnary(tok, pos, result, error)) return false;
            result = (-result) & 0xFFFF;
            return true;
        }
        if (tok[pos] == "~") {
            pos++;
            if (!parseUnary(tok, pos, result, error)) return false;
            result = (~result) & 0xFFFF;
            return true;
        }
        return parsePrimary(tok, pos, result, error);
    }
    bool parsePrimary(const vector<string>& tok, size_t& pos, int& result, string& error) {
        if (pos >= tok.size()) { error = "Unexpected end of expression"; return false; }
        if (tok[pos] == "(") {
            pos++;
            if (!parseOr(tok, pos, result, error)) return false;
            if (pos >= tok.size() || tok[pos] != ")") { error = "Missing ')'"; return false; }
            pos++;
            return true;
        }
        if (tok[pos] == "defined") {
            pos++;
            if (pos >= tok.size() || tok[pos] != "(") { error = "defined() requires '('"; return false; }
            pos++;
            if (pos >= tok.size()) { error = "defined() requires identifier"; return false; }
            string name = tok[pos++];
            if (pos >= tok.size() || tok[pos] != ")") { error = "defined() requires ')'"; return false; }
            pos++;
            result = isDefined(name) ? 1 : 0;
            return true;
        }
        if (isdigit((unsigned char)tok[pos][0]) || (tok[pos].size() > 1 && tok[pos][0] == '0' && (tok[pos][1] == 'x' || tok[pos][1] == 'X'))) {
            result = (int)strtol(tok[pos].c_str(), nullptr, 0);
            pos++;
            return true;
        }
        if (isalpha((unsigned char)tok[pos][0]) || tok[pos][0] == '_') {
            int val;
            if (getMacroValue(tok[pos], val)) {
                result = val;
                pos++;
                return true;
            }
            result = 0;
            pos++;
            return true;
        }
        error = "Invalid token in expression: " + tok[pos];
        return false;
    }

    bool evaluateExpression(const string& expr, int& result, string& error) {
        string e = expr;
        e.erase(remove_if(e.begin(), e.end(), ::isspace), e.end());
        if (e.empty()) {
            result = 0;
            return true;
        }
        vector<string> tok = tokenizeExpr(e);
        if (tok.empty()) {
            result = 0;
            return true;
        }
        size_t pos = 0;
        if (!parseOr(tok, pos, result, error)) return false;
        if (pos < tok.size()) {
            error = "Unexpected token: " + tok[pos];
            return false;
        }
        return true;
    }
};

// ----------------------------------------------------------------------
// Основной ассемблер i8080
// ----------------------------------------------------------------------

// Структура для хранения информации об инструкции
struct Instruction {
    string mnemonic;
    int opcode;
    int length;
    string format; // "r", "r,r", "r,imm8", "imm16", "addr", "cond,addr", "rst", "implied"
    int cycles;
};

// Структура для метки
struct Label {
    string name;
    unsigned int address;   // глобальный адрес (на pass 2 после разрешения секций)
    string section;
    unsigned int offset;
    bool defined;
    vector<unsigned int> references;
    int definitionLine;    // для предупреждения "unused label"
};

struct AtLabelPos {
    string file;
    int line;
    string section;
    unsigned int offset;
};

// Ассемблерный макрос (MACRO/ENDM)
struct AsmMacro {
    vector<string> params;
    vector<string> body;
};

class Assembler {
private:
    map<string, Instruction> instructionSet;
    map<string, Label> symbolTable;
    map<string, unsigned int> equTable;
    map<string, AsmMacro> asmMacros_;
    map<string, vector<pair<string, int>>> structDefs_;
    int macroInvocationCounter_;
    vector<pair<unsigned int, vector<unsigned char>>> codeSegments;
    string currentSection_;
    map<string, unsigned int> sectionAddress_;
    map<string, vector<pair<unsigned int, vector<unsigned char>>>> sectionSegments_;
    vector<string> sectionOrder_;
    map<string, unsigned int> sectionSize_;
    map<string, unsigned int> sectionStart_;
    vector<pair<string, unsigned int>> listing;

    unsigned int currentAddress;
    unsigned int orgAddress;
    int pass;
    bool generateListing;
    bool verbose;
    bool listOn_;
    string listingTitle_;
    string currentSourceFile_;
    string outputFormat_;  // "bin", "hex" или "obj"
    int warnLevel_;        // 0 = только ошибки, 1 = ошибки + предупреждения
    bool werror_;          // предупреждения как ошибки
    set<string> publicSymbols_;
    set<string> extrnSymbols_;
    string cpuMode_;
    struct RelocEntry { string section; unsigned int offset; int length; string symbol; };
    vector<RelocEntry> relocations_;
    vector<AtLabelPos> atF_list_;
    int procEndpBalance_;
    int ldirPseudoCounter_;

    int globalAddressFor(const string& section, unsigned int offset) const {
        if (pass == 2 && sectionStart_.count(section))
            return (int)(sectionStart_.at(section) + offset);
        return (int)offset;
    }

    string srcLocMsg(int lineNum, const string& msg) const {
        return currentSourceFile_ + ":" + to_string(lineNum) + ": " + msg;
    }
    void throwAt(int lineNum, const string& msg) const {
        throw runtime_error(srcLocMsg(lineNum, msg));
    }
    void warn(int lineNum, const string& msg) const {
        if (warnLevel_ < 1) return;
        cerr << currentSourceFile_ << ":" << lineNum << ": warning: " << msg << endl;
        if (werror_) throw runtime_error(srcLocMsg(lineNum, "warning treated as error: " + msg));
    }
    void checkImm8(int value, int lineNum) {
        if (warnLevel_ >= 1 && (value & ~0xFF) != 0)
            warn(lineNum, "expression overflow (8-bit), value truncated: " + to_string(value));
    }
    void checkAddr16(int addr, int lineNum, bool isJumpOrCall) {
        if (warnLevel_ >= 1) {
            if (isJumpOrCall && addr == 0)
                warn(lineNum, "jump/call to address 0 (undefined label?)");
            if ((addr & ~0xFFFF) != 0)
                warn(lineNum, "expression overflow (16-bit), value truncated");
        }
    }
    void warn8085Only(int lineNum, const string& mnemonic) {
        if (cpuMode_ == "8080" && warnLevel_ >= 1)
            warn(lineNum, "8085 instruction '" + mnemonic + "' used in 8080 mode");
    }

    // Синонимы мнемоник: J→JMP, C→CALL, R→RET (M не используем — конфликт с регистром M)
    string resolveMnemonicSynonym(const string& m) const {
        if (m == "J") return "JMP";
        if (m == "C") return "CALL";
        if (m == "R") return "RET";
        return "";
    }

    // Вспомогательные функции
    string toUpper(const string& str) const {
        string result = str;
        transform(result.begin(), result.end(), result.begin(), ::toupper);
        return result;
    }

    string toLower(const string& str) {
        string result = str;
        transform(result.begin(), result.end(), result.begin(), ::tolower);
        return result;
    }

    // Удаление комментариев и лишних пробелов
    string cleanLine(const string& line) {
        size_t commentPos = line.find(';');
        string clean = (commentPos != string::npos) ? line.substr(0, commentPos) : line;

        string result;
        bool inQuotes = false;
        char quoteChar = 0;

        for (size_t i = 0; i < clean.length(); i++) {
            char c = clean[i];

            if (c == '"' || c == '\'') {
                if (!inQuotes) {
                    inQuotes = true;
                    quoteChar = c;
                } else if (c == quoteChar) {
                    inQuotes = false;
                }
                result += c;
            } else if (inQuotes) {
                result += c;
            } else if (isspace(c)) {
                if (!result.empty() && !isspace(result.back())) {
                    result += ' ';
                }
            } else {
                result += c;
            }
        }

        if (!result.empty() && isspace(result.back())) {
            result.pop_back();
        }

        return result;
    }

    // Разделение строки на токены
    vector<string> tokenize(const string& line) {
        vector<string> tokens;
        string token;
        bool inQuotes = false;
        char quoteChar = 0;

        for (size_t i = 0; i < line.length(); i++) {
            char c = line[i];

            if (c == '"' || c == '\'') {
                if (!inQuotes) {
                    inQuotes = true;
                    quoteChar = c;
                    if (!token.empty()) {
                        tokens.push_back(token);
                        token.clear();
                    }
                    token += c;
                } else if (c == quoteChar) {
                    inQuotes = false;
                    token += c;
                    tokens.push_back(token);
                    token.clear();
                } else {
                    token += c;
                }
            } else if (inQuotes) {
                token += c;
            } else if (c == ',' || c == '(' || c == ')' || c == '+' || c == '-' ||
                       c == '*' || c == '/' || c == '%' || c == '&' || c == '|' || c == '^') {
                if (!token.empty()) {
                    tokens.push_back(token);
                    token.clear();
                }
                tokens.push_back(string(1, c));
            } else if (c == '<' && i + 1 < line.length() && line[i+1] == '<') {
                if (!token.empty()) { tokens.push_back(token); token.clear(); }
                tokens.push_back("<<"); i++;
            } else if (c == '>' && i + 1 < line.length() && line[i+1] == '>') {
                if (!token.empty()) { tokens.push_back(token); token.clear(); }
                tokens.push_back(">>"); i++;
            } else if (c == '<' || c == '>') {
                if (!token.empty()) { tokens.push_back(token); token.clear(); }
                tokens.push_back(string(1, c));
            } else if (isspace(c)) {
                if (!token.empty()) {
                    tokens.push_back(token);
                    token.clear();
                }
            } else {
                token += c;
            }
        }

        if (!token.empty()) {
            tokens.push_back(token);
        }

        return tokens;
    }

    // Замена целого слова в строке (для подстановки параметров и LOCAL в макросах)
    string replaceWord(const string& s, const string& from, const string& to) const {
        if (from.empty()) return s;
        string result;
        size_t i = 0;
        while (i < s.size()) {
            size_t pos = s.find(from, i);
            if (pos == string::npos) {
                result += s.substr(i);
                break;
            }
            bool leftOk = (pos == 0) || (!isalnum((unsigned char)s[pos-1]) && s[pos-1] != '_');
            bool rightOk = (pos + from.size() >= s.size()) || (!isalnum((unsigned char)s[pos + from.size()]) && s[pos + from.size()] != '_');
            if (leftOk && rightOk) {
                result += s.substr(i, pos - i);
                result += to;
                i = pos + from.size();
            } else {
                result += s.substr(i, pos - i + from.size());
                i = pos + from.size();
            }
        }
        return result;
    }

    bool isMacro(const string& name) const {
        return asmMacros_.find(toUpper(name)) != asmMacros_.end();
    }

    // Раскрытие макроса: подстановка параметров, LOCAL и опционально \@
    vector<string> expandMacro(const string& macroName, const vector<string>& args, int /*lineNum*/) {
        string nameUpper = toUpper(macroName);
        auto it = asmMacros_.find(nameUpper);
        if (it == asmMacros_.end()) return {};
        const AsmMacro& mac = it->second;
        macroInvocationCounter_++;
        int invNum = macroInvocationCounter_;
        string invNumStr = to_string(invNum);

        map<string, string> paramSubst;
        for (size_t i = 0; i < mac.params.size(); i++) {
            string p = mac.params[i]; // как в определении макроса
            paramSubst[p] = (i < args.size()) ? args[i] : "";
            paramSubst[toUpper(p)] = (i < args.size()) ? args[i] : "";
        }
        set<string> localNames;
        for (const string& bodyLine : mac.body) {
            string clean = cleanLine(bodyLine);
            if (clean.empty()) continue;
            vector<string> tok = tokenize(clean);
            if (tok.empty()) continue;
            if (toUpper(tok[0]) == "LOCAL") {
                for (size_t i = 1; i < tok.size(); i++) {
                    if (tok[i] != ",") localNames.insert(tok[i]);
                }
            }
        }
        map<string, string> localSubst;
        for (const string& ln : localNames) {
            localSubst[ln] = "@@_" + nameUpper + "_" + invNumStr + "_" + ln;
        }

        vector<string> result;
        for (const string& bodyLine : mac.body) {
            string clean = cleanLine(bodyLine);
            if (clean.empty()) { result.push_back(bodyLine); continue; }
            vector<string> tok = tokenize(clean);
            if (!tok.empty() && toUpper(tok[0]) == "LOCAL") continue; // не выводим строку LOCAL
            if (!tok.empty() && toUpper(tok[0]) == "EXITM") break;
            string line = bodyLine;
            for (const auto& p : paramSubst)
                line = replaceWord(line, p.first, p.second);
            for (const auto& l : localSubst)
                line = replaceWord(line, l.first, l.second);
            // \@ — номер вызова макроса
            size_t pos = 0;
            for (;;) {
                pos = line.find("\\@", pos);
                if (pos == string::npos) break;
                line.replace(pos, 2, invNumStr);
                pos += invNumStr.size();
            }
            result.push_back(line);
        }
        return result;
    }

    vector<string> readUntilEndm(ifstream& in, string& line, int& lineNum) {
        vector<string> body;
        while (getline(in, line)) {
            lineNum++;
            if (isEndmLine(line)) break;
            body.push_back(line);
        }
        return body;
    }

    static void prependExpanded(deque<string>& q, const vector<string>& lines) {
        for (auto it = lines.rbegin(); it != lines.rend(); ++it)
            q.push_front(*it);
    }

    string substituteParam(const string& line, const string& param, const string& value) const {
        string out = replaceWord(line, param, value);
        return replaceWord(out, toUpper(param), value);
    }

    void expandIrp(const vector<string>& tokens, size_t idx, ifstream& in, string& line, int& lineNum,
                   deque<string>& q, int srcLine) {
        if (idx + 2 >= tokens.size())
            throw runtime_error(srcLocMsg(srcLine, "IRP requires parameter and arguments"));
        string param = tokens[idx + 1];
        vector<string> args;
        for (size_t i = idx + 2; i < tokens.size(); i++)
            if (tokens[i] != ",") args.push_back(tokens[i]);
        if (args.empty())
            throw runtime_error(srcLocMsg(srcLine, "IRP requires at least one argument"));
        vector<string> body = readUntilEndm(in, line, lineNum);
        vector<string> expanded;
        for (const string& arg : args)
            for (const string& bline : body)
                expanded.push_back(substituteParam(bline, param, arg));
        prependExpanded(q, expanded);
    }

    void expandIrpc(const vector<string>& tokens, size_t idx, ifstream& in, string& line, int& lineNum,
                    deque<string>& q, int srcLine) {
        if (idx + 2 >= tokens.size())
            throw runtime_error(srcLocMsg(srcLine, "IRPC requires parameter and string"));
        string param = tokens[idx + 1];
        string str;
        for (size_t i = idx + 2; i < tokens.size(); i++) {
            if (tokens[i] == ",") continue;
            const string& t = tokens[i];
            if (t.size() >= 2 && (t[0] == '"' || t[0] == '\'') && t.back() == t[0])
                for (size_t j = 1; j + 1 < t.size(); j++) str += t[j];
            else
                str += t;
        }
        vector<string> body = readUntilEndm(in, line, lineNum);
        vector<string> expanded;
        for (char c : str) {
            string arg = string("'") + c + "'";
            for (const string& bline : body)
                expanded.push_back(substituteParam(bline, param, arg));
        }
        prependExpanded(q, expanded);
    }

    static void stripTrailingCr(string& s) {
        while (!s.empty() && s.back() == '\r') s.pop_back();
    }

    // Проверка, является ли строка целиком ENDM (после очистки)
    static bool isEndmLine(const string& line) {
        string clean = line;
        size_t c = clean.find(';');
        if (c != string::npos) clean = clean.substr(0, c);
        size_t start = clean.find_first_not_of(" \t");
        if (start == string::npos) return false;
        size_t end = clean.find_first_of(" \t", start);
        string first = (end == string::npos) ? clean.substr(start) : clean.substr(start, end - start);
        stripTrailingCr(first);
        for (char& ch : first) ch = (char)toupper((unsigned char)ch);
        return first == "ENDM";
    }

    static bool isEndrLine(const string& line) {
        string clean = line;
        size_t c = clean.find(';');
        if (c != string::npos) clean = clean.substr(0, c);
        size_t start = clean.find_first_not_of(" \t");
        if (start == string::npos) return false;
        size_t end = clean.find_first_of(" \t", start);
        string first = (end == string::npos) ? clean.substr(start) : clean.substr(start, end - start);
        stripTrailingCr(first);
        for (char& ch : first) ch = (char)toupper((unsigned char)ch);
        return first == "ENDR" || first == "ENDM";
    }

    bool isReptLine(const string& line, size_t idxFirstToken) {
        string clean = cleanLine(line);
        if (clean.empty()) return false;
        vector<string> tok = tokenize(clean);
        if (idxFirstToken >= tok.size()) return false;
        string first = toUpper(tok[idxFirstToken]);
        return first == "REPT" || first == "REPEAT" || first == "DUP";
    }

    static bool isEndsLine(const string& line) {
        string clean = line;
        size_t c = clean.find(';');
        if (c != string::npos) clean = clean.substr(0, c);
        size_t start = clean.find_first_not_of(" \t\r\n");
        if (start == string::npos) return false;
        size_t end = clean.find_first_of(" \t\r\n", start);
        string first = (end == string::npos) ? clean.substr(start) : clean.substr(start, end - start);
        if (first.size() != 4) return false;
        for (char& ch : first) ch = (char)toupper((unsigned char)ch);
        return first == "ENDS";
    }

    int getStructSize(const string& name) const {
        string uname = toUpper(name);
        auto it = structDefs_.find(uname);
        if (it == structDefs_.end()) return 0;
        int total = 0;
        for (const auto& p : it->second) total += p.second;
        return total;
    }

    int getStructFieldOffset(const string& structName, const string& fieldName) const {
        auto it = structDefs_.find(toUpper(structName));
        if (it == structDefs_.end()) return -1;
        string fname = fieldName;
        int offset = 0;
        for (const auto& p : it->second) {
            if (toUpper(p.first) == toUpper(fname)) return offset;
            offset += p.second;
        }
        return -1;
    }

    bool collectStructDefs(const string& path) {
        ifstream in(path.c_str());
        if (!in) return false;
        string line;
        while (getline(in, line)) {
            if (line.size() >= 6 && line.compare(0, 6, "#line ") == 0) continue;
            string clean = cleanLine(line);
            vector<string> tokens = tokenize(clean);
            if (tokens.empty()) continue;
            size_t idx = 0;
            if (tokens[idx].back() == ':') idx++;
            if (idx >= tokens.size()) continue;
            if (toUpper(tokens[idx]) != "STRUCT" || idx + 1 >= tokens.size()) continue;
            string structName = toUpper(tokens[idx + 1]);
            vector<pair<string, int>> fields;
            while (getline(in, line)) {
                if (line.size() >= 6 && line.compare(0, 6, "#line ") == 0) continue;
                if (isEndsLine(line)) break;
                string fline = cleanLine(line);
                vector<string> ft = tokenize(fline);
                if (ft.empty()) continue;
                string fname = ft[0];
                int fsize = 1;
                if (ft.size() >= 2) {
                    string s2 = toUpper(ft[1]);
                    if (s2 == "WORD") fsize = 2;
                    else if (s2 == "BYTE") fsize = 1;
                    else if (isNumber(ft[1])) fsize = parseNumber(ft[1]);
                    if (fsize < 1) fsize = 1;
                }
                fields.push_back({fname, fsize});
            }
            structDefs_[structName] = fields;
        }
        return true;
    }

    // Проверка, является ли строка целиком MACRO (первый токен)
    bool isMacroDirective(const string& line, string& outName, vector<string>& outParams) {
        string clean = cleanLine(line);
        if (clean.empty()) return false;
        vector<string> tok = tokenize(clean);
        size_t idx = 0;
        if (idx < tok.size() && tok[idx].back() == ':') idx++;
        if (idx >= tok.size()) return false;
        if (toUpper(tok[idx]) != "MACRO") return false;
        idx++;
        if (idx >= tok.size()) { outName = ""; outParams.clear(); return true; }
        outName = tok[idx++];
        outParams.clear();
        while (idx < tok.size()) {
            if (tok[idx] != ",") outParams.push_back(tok[idx]);
            idx++;
        }
        return true;
    }

    // Проверка, является ли строка вызовом макроса; возвращает имя макроса и аргументы
    bool getMacroInvocation(const string& line, size_t idxFirstToken, string& outName, vector<string>& outArgs) {
        string clean = cleanLine(line);
        if (clean.empty()) return false;
        vector<string> tok = tokenize(clean);
        if (idxFirstToken >= tok.size()) return false;
        string first = toUpper(tok[idxFirstToken]);
        if (asmMacros_.find(first) == asmMacros_.end()) return false;
        outName = first;
        outArgs.clear();
        for (size_t i = idxFirstToken + 1; i < tok.size(); i++) {
            if (tok[i] != ",") outArgs.push_back(tok[i]);
        }
        return true;
    }

    // Проверка, является ли строка числом
    bool isNumber(const string& str) {
        if (str.empty()) return false;

        // Шестнадцатеричное: 0x..., ...h
        regex hexRegex("^0[xX][0-9A-Fa-f]+$|^[0-9A-Fa-f]+[hH]$");
        if (regex_match(str, hexRegex)) return true;

        // Двоичное: ...b
        regex binRegex("^[01]+[bB]$");
        if (regex_match(str, binRegex)) return true;

        // Восьмеричное: ...o, 0...
        regex octRegex("^0[0-7]+[oO]?$|^[0-7]+[oO]$");
        if (regex_match(str, octRegex)) return true;

        // Десятичное
        for (char c : str) {
            if (!isdigit(c) && c != '-' && c != '+') {
                return false;
            }
        }
        return true;
    }

    // Преобразование строки в число (поддерживаются суффиксы h, b, o, d, 0x)
    int parseNumber(const string& str) {
        string s = toUpper(str);

        if (s.find("0X") == 0) {
            return stoi(s.substr(2), nullptr, 16);
        } else if (s.back() == 'H') {
            return stoi(s.substr(0, s.length() - 1), nullptr, 16);
        } else if (s.back() == 'B') {
            return stoi(s.substr(0, s.length() - 1), nullptr, 2);
        } else if (s.back() == 'O' || (s.length() > 1 && s[0] == '0' && s[1] != 'X')) {
            string num = s;
            if (num.back() == 'O') num = num.substr(0, num.length() - 1);
            return stoi(num, nullptr, 8);
        } else if (s.back() == 'D' || isdigit(s[0])) {
            string num = s;
            if (num.back() == 'D') num = num.substr(0, num.length() - 1);
            return stoi(num);
        }

        return 0;
    }

    // Получение кода регистра
    int getRegisterCode(const string& reg) {
        string r = toUpper(reg);
        if (r == "A" || r == "PSW") return 7;
        if (r == "B") return 0;
        if (r == "C") return 1;
        if (r == "D") return 2;
        if (r == "E") return 3;
        if (r == "H") return 4;
        if (r == "L") return 5;
        if (r == "M") return 6;
        if (r == "SP") return 3; // для пар регистров
        return -1;
    }

    // Получение кода пары регистров
    int getRegisterPairCode(const string& regpair) {
        string r = toUpper(regpair);
        if (r == "B" || r == "BC") return 0;
        if (r == "D" || r == "DE") return 1;
        if (r == "H" || r == "HL") return 2;
        if (r == "SP" || r == "PSW") return 3;
        return -1;
    }

    // Получение кода условия
    int getConditionCode(const string& cond) {
        string c = toUpper(cond);
        if (c == "NZ") return 0;
        if (c == "Z") return 1;
        if (c == "NC") return 2;
        if (c == "C") return 3;
        if (c == "PO") return 4;
        if (c == "PE") return 5;
        if (c == "P") return 6;
        if (c == "M") return 7;
        return -1;
    }

    // Инициализация набора инструкций (не используется в полной мере, т.к. разбираем через case)
    void initInstructionSet() {
        // Можно оставить пустым, все обрабатывается в ProcessInstruction
    }

    int getSymbolValue(const string& name, int lineNum) {
        if (name == "@F" || name == "@B") {
            auto isAfter = [](const string& f1, int l1, const string& f2, int l2) {
                return (f1 > f2) || (f1 == f2 && l1 > l2);
            };
            auto isBefore = [](const string& f1, int l1, const string& f2, int l2) {
                return (f1 < f2) || (f1 == f2 && l1 < l2);
            };
            if (name == "@F") {
                for (const auto& e : atF_list_) {
                    if (isAfter(e.file, e.line, currentSourceFile_, lineNum))
                        return globalAddressFor(e.section, e.offset);
                }
                if (pass == 1) return 0;
                throwAt(lineNum, "Undefined @F");
                return 0;
            }
            int addr = 0;
            bool found = false;
            for (const auto& e : atF_list_) {
                if (isBefore(e.file, e.line, currentSourceFile_, lineNum)) {
                    addr = globalAddressFor(e.section, e.offset);
                    found = true;
                }
            }
            if (!found && pass == 2) throwAt(lineNum, "Undefined @B");
            return pass == 1 ? 0 : addr;
        }
        auto it = symbolTable.find(name);
        if (it != symbolTable.end()) {
            Label& lb = it->second;
            if (pass == 2) lb.references.push_back(lineNum);
            if (pass == 1) return 0;
            if (!lb.section.empty() && sectionStart_.count(lb.section))
                return (int)(sectionStart_[lb.section] + lb.offset);
            return (int)lb.address;
        }
        auto equIt = equTable.find(name);
        if (equIt != equTable.end()) return (int)equIt->second;
        if (extrnSymbols_.count(name)) {
            if (pass == 1) return 0;
            if (outputFormat_ == "obj") return 0;
            throwAt(lineNum, "undefined external: " + name);
        }
        if (pass == 1) return 0;
        throwAt(lineNum, "Undefined symbol: " + name);
        return 0;
    }
    bool isSymbolDefined(const string& name) {
        return symbolTable.count(name) || equTable.count(name);
    }
    bool isSingleExtrnRef(const vector<string>& operands, string& outSymbol) {
        if (operands.size() != 1) return false;
        const string& s = operands[0];
        if (s.empty() || isNumber(s) || s == "+" || s == "-" || s == "(" || s == ")") return false;
        if (extrnSymbols_.count(s)) { outSymbol = s; return true; }
        return false;
    }

    // Разбор выражения
    int evaluateExpression(const vector<string>& tokens, int lineNum) {
        if (tokens.empty()) return 0;
        size_t pos = 0;
        return parseExpr(tokens, pos, lineNum);
    }
    int parseExpr(const vector<string>& tokens, size_t& pos, int lineNum) {
        int r = parseTerm(tokens, pos, lineNum);
        while (pos < tokens.size()) {
            string t = tokens[pos];
            if (t == ")" || t == ",") break;
            if (t == "+") { pos++; r = (r + parseTerm(tokens, pos, lineNum)) & 0xFFFF; }
            else if (t == "-") { pos++; r = (r - parseTerm(tokens, pos, lineNum)) & 0xFFFF; }
            else break;
        }
        return r & 0xFFFF;
    }
    int parseTerm(const vector<string>& tokens, size_t& pos, int lineNum) {
        int r = parseUnary(tokens, pos, lineNum);
        while (pos < tokens.size()) {
            string t = tokens[pos];
            if (t == ")" || t == "," || t == "+" || t == "-") break;
            if (t == "*") { pos++; r = (r * parseUnary(tokens, pos, lineNum)) & 0xFFFF; }
            else if (t == "/") { pos++; int b = parseUnary(tokens, pos, lineNum); r = (b ? r / b : 0) & 0xFFFF; }
            else if (t == "%") { pos++; int b = parseUnary(tokens, pos, lineNum); r = (b ? r % b : 0) & 0xFFFF; }
            else if (t == "<<") { pos++; r = (r << (parseUnary(tokens, pos, lineNum) & 15)) & 0xFFFF; }
            else if (t == ">>") { pos++; r = (r >> (parseUnary(tokens, pos, lineNum) & 15)) & 0xFFFF; }
            else if (t == "&") { pos++; r = (r & parseUnary(tokens, pos, lineNum)) & 0xFFFF; }
            else if (t == "|") { pos++; r = (r | parseUnary(tokens, pos, lineNum)) & 0xFFFF; }
            else if (t == "^") { pos++; r = (r ^ parseUnary(tokens, pos, lineNum)) & 0xFFFF; }
            else break;
        }
        return r;
    }
    int parseUnary(const vector<string>& tokens, size_t& pos, int lineNum) {
        if (pos >= tokens.size()) return 0;
        string t = tokens[pos];
        if (t == "-") { pos++; return (-parseUnary(tokens, pos, lineNum)) & 0xFFFF; }
        if (t == "~") { pos++; return (~parseUnary(tokens, pos, lineNum)) & 0xFFFF; }
        return parsePrimary(tokens, pos, lineNum);
    }
    int parsePrimary(const vector<string>& tokens, size_t& pos, int lineNum) {
        if (pos >= tokens.size()) return 0;
        string t = tokens[pos];
        if (t == "$") {
            pos++;
            if (pass == 2 && sectionStart_.count(currentSection_))
                return (int)(sectionStart_[currentSection_] + currentAddress);
            return (int)currentAddress;
        }
        if (isNumber(t)) { int v = parseNumber(t); pos++; return v; }
        if (toUpper(t) == "HIGH" && pos + 1 < tokens.size() && tokens[pos+1] == "(") {
            pos += 2; int v = parseExpr(tokens, pos, lineNum);
            if (pos < tokens.size() && tokens[pos] == ")") pos++;
            return (v >> 8) & 0xFF;
        }
        if (toUpper(t) == "LOW" && pos + 1 < tokens.size() && tokens[pos+1] == "(") {
            pos += 2; int v = parseExpr(tokens, pos, lineNum);
            if (pos < tokens.size() && tokens[pos] == ")") pos++;
            return v & 0xFF;
        }
        if (toUpper(t) == "DEFINED" && pos + 1 < tokens.size() && tokens[pos+1] == "(") {
            pos += 2;
            if (pos < tokens.size()) { string sym = tokens[pos++]; if (pos < tokens.size() && tokens[pos] == ")") pos++; return isSymbolDefined(sym) ? 1 : 0; }
            return 0;
        }
        if (toUpper(t) == "SIZEOF" && pos + 1 < tokens.size() && tokens[pos+1] == "(") {
            pos += 2;
            if (pos >= tokens.size()) return 0;
            string inner = tokens[pos++];
            if (pos < tokens.size() && tokens[pos] == ")") pos++;
            int sz = getStructSize(inner);
            if (sz > 0) return sz;
            string sec = toUpper(inner);
            if (sectionSize_.count(sec)) return (int)sectionSize_[sec];
            return 0;
        }
        size_t dot = t.find('.');
        if (dot != string::npos && dot > 0 && dot < t.size() - 1) {
            int off = getStructFieldOffset(t.substr(0, dot), t.substr(dot + 1));
            if (off >= 0) { pos++; return off; }
        }
        if (t == "(") { pos++; int v = parseExpr(tokens, pos, lineNum); if (pos < tokens.size() && tokens[pos] == ")") pos++; return v; }
        int v = getSymbolValue(t, lineNum); pos++; return v & 0xFFFF;
    }

    static string trimToken(const string& s) {
        size_t a = s.find_first_not_of(" \t\r\n");
        if (a == string::npos) return "";
        size_t b = s.find_last_not_of(" \t\r\n");
        return s.substr(a, b - a + 1);
    }

    static string innerParenToken(const string& op) {
        string p = trimToken(op);
        if (p.size() >= 2 && p[0] == '(' && p.back() == ')')
            return trimToken(p.substr(1, p.size() - 2));
        return "";
    }

    bool tryExpandPseudo(const string& mnemonic, const vector<string>& operands,
                         string& outMnemonic, vector<string>& outOperands) const {
        string u = toUpper(mnemonic);
        if (u != "LD" || operands.empty()) return false;

        if (operands.size() >= 2 && toUpper(operands[0]) == "A") {
            string rp = innerParenToken(operands[1]);
            if (!rp.empty()) {
                string ru = toUpper(rp);
                if (ru == "BC" || ru == "B") { outMnemonic = "LDAX"; outOperands = {"B"}; return true; }
                if (ru == "DE" || ru == "D") { outMnemonic = "LDAX"; outOperands = {"D"}; return true; }
            }
        }
        if (operands.size() >= 2 && toUpper(operands[1]) == "A") {
            string rp = innerParenToken(operands[0]);
            if (!rp.empty()) {
                string ru = toUpper(rp);
                if (ru == "BC" || ru == "B") { outMnemonic = "STAX"; outOperands = {"B"}; return true; }
                if (ru == "DE" || ru == "D") { outMnemonic = "STAX"; outOperands = {"D"}; return true; }
            }
        }
        if (operands.size() >= 4 && toUpper(operands[0]) == "A" && operands[1] == "(" && operands[3] == ")") {
            string rp = toUpper(operands[2]);
            if (rp == "BC" || rp == "B") { outMnemonic = "LDAX"; outOperands = {"B"}; return true; }
            if (rp == "DE" || rp == "D") { outMnemonic = "LDAX"; outOperands = {"D"}; return true; }
        }
        if (operands.size() >= 4 && operands[0] == "(" && operands[2] == ")" && toUpper(operands[3]) == "A") {
            string rp = toUpper(operands[1]);
            if (rp == "BC" || rp == "B") { outMnemonic = "STAX"; outOperands = {"B"}; return true; }
            if (rp == "DE" || rp == "D") { outMnemonic = "STAX"; outOperands = {"D"}; return true; }
        }
        return false;
    }

    bool tryExpandZ80Block(const string& mnemonic, const vector<string>& operands,
                           vector<string>& outLines, int lineNum) {
        string u = toUpper(mnemonic);
        if (u != "LDI" && u != "LDIR" && u != "LDDR" && u != "CPI" && u != "CPIR" && u != "CPD" && u != "CPDR"
            && u != "INI" && u != "INIR" && u != "IND" && u != "INDR"
            && u != "OUTI" && u != "OTIR" && u != "OUTD" && u != "OUTDR")
            return false;
        if (u == "CPI" && !operands.empty())
            return false;
        if (!operands.empty())
            throwAt(lineNum, u + " takes no operands");
        vector<string> lines;
        if (u == "LDI") {
            lines = { "MOV A,M", "STAX D", "INX H", "INX D", "DCX B" };
        } else if (u == "CPI") {
            lines = { "CMP M", "INX H", "DCX B" };
        } else if (u == "CPD") {
            lines = { "CMP M", "DCX H", "DCX B" };
        } else if (u == "INI") {
            ldirPseudoCounter_++;
            string lbl = "INI_" + to_string(ldirPseudoCounter_);
            lines = {
                lbl + ": MOV A,C",
                "STA " + lbl + "+5",
                "IN 0",
                "MOV M,A",
                "INX H",
                "DCX B",
            };
        } else if (u == "OUTI") {
            ldirPseudoCounter_++;
            string lbl = "OUTI_" + to_string(ldirPseudoCounter_);
            lines = {
                lbl + ": MOV A,C",
                "STA " + lbl + "+6",
                "MOV A,M",
                "OUT 0",
                "INX H",
                "DCX B",
            };
        } else if (u == "IND") {
            ldirPseudoCounter_++;
            string lbl = "IND_" + to_string(ldirPseudoCounter_);
            lines = {
                lbl + ": MOV A,C",
                "STA " + lbl + "+5",
                "IN 0",
                "MOV M,A",
                "DCX H",
                "DCX B",
            };
        } else if (u == "OUTD") {
            ldirPseudoCounter_++;
            string lbl = "OUTD_" + to_string(ldirPseudoCounter_);
            lines = {
                lbl + ": MOV A,C",
                "STA " + lbl + "+6",
                "MOV A,M",
                "OUT 0",
                "DCX H",
                "DCX B",
            };
        } else {
            ldirPseudoCounter_++;
            string lbl = u + "_" + to_string(ldirPseudoCounter_);
            if (u == "LDIR") {
                lines = {
                    lbl + ": MOV A,M",
                    "STAX D",
                    "INX H",
                    "INX D",
                    "DCX B",
                    "JNZ " + lbl,
                };
            } else if (u == "LDDR") {
                lines = {
                    lbl + ": MOV A,M",
                    "STAX D",
                    "DCX H",
                    "DCX D",
                    "DCX B",
                    "JNZ " + lbl,
                };
            } else if (u == "CPIR") {
                string hit = lbl + "_hit";
                string done = lbl + "_done";
                lines = {
                    lbl + ": CMP M",
                    "JZ " + hit,
                    "INX H",
                    "DCX B",
                    "JNZ " + lbl,
                    "JMP " + done,
                    hit + ": INX H",
                    "DCX B",
                    done + ":",
                };
            } else if (u == "CPDR") {
                string hit = lbl + "_hit";
                string done = lbl + "_done";
                lines = {
                    lbl + ": CMP M",
                    "JZ " + hit,
                    "DCX H",
                    "DCX B",
                    "JNZ " + lbl,
                    "JMP " + done,
                    hit + ": DCX H",
                    "DCX B",
                    done + ":",
                };
            } else if (u == "INIR") {
                lines = {
                    lbl + ": MOV A,C",
                    "STA " + lbl + "+5",
                    "IN 0",
                    "MOV M,A",
                    "INX H",
                    "DCX B",
                    "JNZ " + lbl,
                };
            } else if (u == "OTIR") {
                lines = {
                    lbl + ": MOV A,C",
                    "STA " + lbl + "+6",
                    "MOV A,M",
                    "OUT 0",
                    "INX H",
                    "DCX B",
                    "JNZ " + lbl,
                };
            } else if (u == "INDR") {
                lines = {
                    lbl + ": MOV A,C",
                    "STA " + lbl + "+5",
                    "IN 0",
                    "MOV M,A",
                    "DCX H",
                    "DCX B",
                    "JNZ " + lbl,
                };
            } else if (u == "OUTDR") {
                lines = {
                    lbl + ": MOV A,C",
                    "STA " + lbl + "+6",
                    "MOV A,M",
                    "OUT 0",
                    "DCX H",
                    "DCX B",
                    "JNZ " + lbl,
                };
            }
        }
        outLines = lines;
        return true;
    }

    // Генерация кода для инструкции
    vector<unsigned char> generateInstruction(const string& mnemonic, const vector<string>& operands, int lineNum) {
        vector<unsigned char> code;
        string upperMnemonic = toUpper(mnemonic);

        // Используем большой case для всех инструкций i8080
        if (upperMnemonic == "NOP") {
            code.push_back(0x00);
        }
        else if (upperMnemonic == "DSUB") { warn8085Only(lineNum, "DSUB"); code.push_back(0x08); }
        else if (upperMnemonic == "ARHL") { warn8085Only(lineNum, "ARHL"); code.push_back(0x10); }
        else if (upperMnemonic == "RDEL") { warn8085Only(lineNum, "RDEL"); code.push_back(0x18); }
        else if (upperMnemonic == "LXI") {
            if (operands.size() < 2) throwAt(lineNum, "LXI requires two operands");
            int pairCode = getRegisterPairCode(operands[0]);
            if (pairCode < 0) throwAt(lineNum, "Invalid register pair: " + operands[0]);
            int value = evaluateExpression(vector<string>(operands.begin()+1, operands.end()), lineNum);
            unsigned char opcode;
            switch (pairCode) {
                case 0: opcode = 0x01; break;
                case 1: opcode = 0x11; break;
                case 2: opcode = 0x21; break;
                case 3: opcode = 0x31; break;
                default: opcode = 0;
            }
            code.push_back(opcode);
            code.push_back(value & 0xFF);
            code.push_back((value >> 8) & 0xFF);
            checkAddr16(value, lineNum, false);
        }
        else if (upperMnemonic == "MVI") {
            if (operands.size() < 2) throwAt(lineNum, "MVI requires two operands");
            int regCode = getRegisterCode(operands[0]);
            if (regCode < 0) throwAt(lineNum, "Invalid register: " + operands[0]);
            int value = evaluateExpression(vector<string>(operands.begin()+1, operands.end()), lineNum);
            unsigned char opcode = 0x06 + (regCode << 3);
            code.push_back(opcode);
            code.push_back(value & 0xFF);
            checkImm8(value, lineNum);
        }
        else if (upperMnemonic == "LDHI") {
            warn8085Only(lineNum, "LDHI");
            if (operands.size() < 1) throwAt(lineNum, "LDHI requires one operand");
            int value = evaluateExpression(operands, lineNum);
            code.push_back(0x28);
            code.push_back(value & 0xFF);
            checkImm8(value, lineNum);
        }
        else if (upperMnemonic == "LDSI") {
            warn8085Only(lineNum, "LDSI");
            if (operands.size() < 1) throwAt(lineNum, "LDSI requires one operand");
            int value = evaluateExpression(operands, lineNum);
            code.push_back(0x38);
            code.push_back(value & 0xFF);
            checkImm8(value, lineNum);
        }
        else if (upperMnemonic == "MOV") {
            if (operands.size() < 2) throwAt(lineNum, "MOV requires two operands");
            int dest = getRegisterCode(operands[0]);
            int src = getRegisterCode(operands[1]);
            if (dest < 0 || src < 0) throwAt(lineNum, "Invalid register");
            code.push_back(0x40 + (dest << 3) + src);
        }
        else if (upperMnemonic == "STAX") {
            if (operands.size() < 1) throwAt(lineNum, "STAX requires one operand");
            int pairCode = getRegisterPairCode(operands[0]);
            if (pairCode != 0 && pairCode != 1) throwAt(lineNum, "STAX supports only B and D");
            code.push_back(pairCode == 0 ? 0x02 : 0x12);
        }
        else if (upperMnemonic == "LDAX") {
            if (operands.size() < 1) throwAt(lineNum, "LDAX requires one operand");
            int pairCode = getRegisterPairCode(operands[0]);
            if (pairCode != 0 && pairCode != 1) throwAt(lineNum, "LDAX supports only B and D");
            code.push_back(pairCode == 0 ? 0x0A : 0x1A);
        }
        else if (upperMnemonic == "INR") {
            if (operands.size() < 1) throwAt(lineNum, "INR requires one operand");
            int regCode = getRegisterCode(operands[0]);
            if (regCode < 0) throwAt(lineNum, "Invalid register");
            code.push_back(0x04 + (regCode << 3));
        }
        else if (upperMnemonic == "DCR") {
            if (operands.size() < 1) throwAt(lineNum, "DCR requires one operand");
            int regCode = getRegisterCode(operands[0]);
            if (regCode < 0) throwAt(lineNum, "Invalid register");
            code.push_back(0x05 + (regCode << 3));
        }
        else if (upperMnemonic == "INX") {
            if (operands.size() < 1) throwAt(lineNum, "INX requires one operand");
            int pairCode = getRegisterPairCode(operands[0]);
            if (pairCode < 0) throwAt(lineNum, "Invalid register pair");
            switch (pairCode) {
                case 0: code.push_back(0x03); break;
                case 1: code.push_back(0x13); break;
                case 2: code.push_back(0x23); break;
                case 3: code.push_back(0x33); break;
            }
        }
        else if (upperMnemonic == "DCX") {
            if (operands.size() < 1) throwAt(lineNum, "DCX requires one operand");
            int pairCode = getRegisterPairCode(operands[0]);
            if (pairCode < 0) throwAt(lineNum, "Invalid register pair");
            switch (pairCode) {
                case 0: code.push_back(0x0B); break;
                case 1: code.push_back(0x1B); break;
                case 2: code.push_back(0x2B); break;
                case 3: code.push_back(0x3B); break;
            }
        }
        else if (upperMnemonic == "DAD") {
            if (operands.size() < 1) throwAt(lineNum, "DAD requires one operand");
            int pairCode = getRegisterPairCode(operands[0]);
            if (pairCode < 0) throwAt(lineNum, "Invalid register pair");
            switch (pairCode) {
                case 0: code.push_back(0x09); break;
                case 1: code.push_back(0x19); break;
                case 2: code.push_back(0x29); break;
                case 3: code.push_back(0x39); break;
            }
        }
        else if (upperMnemonic == "ADD") {
            if (operands.size() < 1) throwAt(lineNum, "ADD requires one operand");
            int regCode = getRegisterCode(operands[0]);
            if (regCode < 0) throwAt(lineNum, "Invalid register");
            code.push_back(0x80 + regCode);
        }
        else if (upperMnemonic == "ADC") {
            if (operands.size() < 1) throwAt(lineNum, "ADC requires one operand");
            int regCode = getRegisterCode(operands[0]);
            if (regCode < 0) throwAt(lineNum, "Invalid register");
            code.push_back(0x88 + regCode);
        }
        else if (upperMnemonic == "SUB") {
            if (operands.size() < 1) throwAt(lineNum, "SUB requires one operand");
            int regCode = getRegisterCode(operands[0]);
            if (regCode < 0) throwAt(lineNum, "Invalid register");
            code.push_back(0x90 + regCode);
        }
        else if (upperMnemonic == "SBB") {
            if (operands.size() < 1) throwAt(lineNum, "SBB requires one operand");
            int regCode = getRegisterCode(operands[0]);
            if (regCode < 0) throwAt(lineNum, "Invalid register");
            code.push_back(0x98 + regCode);
        }
        else if (upperMnemonic == "ANA") {
            if (operands.size() < 1) throwAt(lineNum, "ANA requires one operand");
            int regCode = getRegisterCode(operands[0]);
            if (regCode < 0) throwAt(lineNum, "Invalid register");
            code.push_back(0xA0 + regCode);
        }
        else if (upperMnemonic == "XRA") {
            if (operands.size() < 1) throwAt(lineNum, "XRA requires one operand");
            int regCode = getRegisterCode(operands[0]);
            if (regCode < 0) throwAt(lineNum, "Invalid register");
            code.push_back(0xA8 + regCode);
        }
        else if (upperMnemonic == "ORA") {
            if (operands.size() < 1) throwAt(lineNum, "ORA requires one operand");
            int regCode = getRegisterCode(operands[0]);
            if (regCode < 0) throwAt(lineNum, "Invalid register");
            code.push_back(0xB0 + regCode);
        }
        else if (upperMnemonic == "CMP") {
            if (operands.size() < 1) throwAt(lineNum, "CMP requires one operand");
            int regCode = getRegisterCode(operands[0]);
            if (regCode < 0) throwAt(lineNum, "Invalid register");
            code.push_back(0xB8 + regCode);
        }
        else if (upperMnemonic == "ADI") {
            if (operands.size() < 1) throwAt(lineNum, "ADI requires one operand");
            int value = evaluateExpression(operands, lineNum);
            code.push_back(0xC6);
            code.push_back(value & 0xFF);
        }
        else if (upperMnemonic == "ACI") {
            if (operands.size() < 1) throwAt(lineNum, "ACI requires one operand");
            int value = evaluateExpression(operands, lineNum);
            code.push_back(0xCE);
            code.push_back(value & 0xFF);
        }
        else if (upperMnemonic == "SUI") {
            if (operands.size() < 1) throwAt(lineNum, "SUI requires one operand");
            int value = evaluateExpression(operands, lineNum);
            code.push_back(0xD6);
            code.push_back(value & 0xFF);
        }
        else if (upperMnemonic == "SBI") {
            if (operands.size() < 1) throwAt(lineNum, "SBI requires one operand");
            int value = evaluateExpression(operands, lineNum);
            code.push_back(0xDE);
            code.push_back(value & 0xFF);
        }
        else if (upperMnemonic == "ANI") {
            if (operands.size() < 1) throwAt(lineNum, "ANI requires one operand");
            int value = evaluateExpression(operands, lineNum);
            code.push_back(0xE6);
            code.push_back(value & 0xFF);
        }
        else if (upperMnemonic == "XRI") {
            if (operands.size() < 1) throwAt(lineNum, "XRI requires one operand");
            int value = evaluateExpression(operands, lineNum);
            code.push_back(0xEE);
            code.push_back(value & 0xFF);
        }
        else if (upperMnemonic == "ORI") {
            if (operands.size() < 1) throwAt(lineNum, "ORI requires one operand");
            int value = evaluateExpression(operands, lineNum);
            code.push_back(0xF6);
            code.push_back(value & 0xFF);
        }
        else if (upperMnemonic == "CPI") {
            if (operands.size() < 1) throwAt(lineNum, "CPI requires one operand");
            int value = evaluateExpression(operands, lineNum);
            code.push_back(0xFE);
            code.push_back(value & 0xFF);
        }
        else if (upperMnemonic == "RLC") { code.push_back(0x07); }
        else if (upperMnemonic == "RRC") { code.push_back(0x0F); }
        else if (upperMnemonic == "RAL") { code.push_back(0x17); }
        else if (upperMnemonic == "RAR") { code.push_back(0x1F); }
        else if (upperMnemonic == "CMA") { code.push_back(0x2F); }
        else if (upperMnemonic == "CMC") { code.push_back(0x3F); }
        else if (upperMnemonic == "STC") { code.push_back(0x37); }
        else if (upperMnemonic == "DAA") { code.push_back(0x27); }
        else if (upperMnemonic == "HLT") { code.push_back(0x76); }
        else if (upperMnemonic == "EI")  { code.push_back(0xFB); }
        else if (upperMnemonic == "DI")  { code.push_back(0xF3); }
        else if (upperMnemonic == "RET") { code.push_back(0xC9); }
        else if (upperMnemonic == "PCHL") { code.push_back(0xE9); }
        else if (upperMnemonic == "SPHL") { code.push_back(0xF9); }
        else if (upperMnemonic == "XCHG") { code.push_back(0xEB); }
        else if (upperMnemonic == "XTHL") { code.push_back(0xE3); }
        else if (upperMnemonic == "RIM") { warn8085Only(lineNum, "RIM"); code.push_back(0x20); }
        else if (upperMnemonic == "SIM") { warn8085Only(lineNum, "SIM"); code.push_back(0x30); }
        else if (upperMnemonic == "RSTV") { warn8085Only(lineNum, "RSTV"); code.push_back(0xCB); }
        // Условные переходы и вызовы
        else if (upperMnemonic == "JMP") {
            if (operands.size() < 1) throwAt(lineNum, "JMP requires an operand");
            code.push_back(0xC3);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "CALL") {
            if (operands.size() < 1) throwAt(lineNum, "CALL requires an operand");
            code.push_back(0xCD);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "JNZ") {
            if (operands.size() < 1) throwAt(lineNum, "JNZ requires an operand");
            code.push_back(0xC2);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "JZ") {
            if (operands.size() < 1) throwAt(lineNum, "JZ requires an operand");
            code.push_back(0xCA);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "JNC") {
            if (operands.size() < 1) throwAt(lineNum, "JNC requires an operand");
            code.push_back(0xD2);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "JC") {
            if (operands.size() < 1) throwAt(lineNum, "JC requires an operand");
            code.push_back(0xDA);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "JPO") {
            if (operands.size() < 1) throwAt(lineNum, "JPO requires an operand");
            code.push_back(0xE2);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "JPE") {
            if (operands.size() < 1) throwAt(lineNum, "JPE requires an operand");
            code.push_back(0xEA);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "JP") {
            if (operands.size() < 1) throwAt(lineNum, "JP requires an operand");
            code.push_back(0xF2);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "JM") {
            if (operands.size() < 1) throwAt(lineNum, "JM requires an operand");
            code.push_back(0xFA);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "JNX5") {
            warn8085Only(lineNum, "JNX5");
            if (operands.size() < 1) throwAt(lineNum, "JNX5 requires an operand");
            code.push_back(0xDD);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "JX5") {
            warn8085Only(lineNum, "JX5");
            if (operands.size() < 1) throwAt(lineNum, "JX5 requires an operand");
            code.push_back(0xFD);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "CNZ") {
            if (operands.size() < 1) throwAt(lineNum, "CNZ requires an operand");
            code.push_back(0xC4);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "CZ") {
            if (operands.size() < 1) throwAt(lineNum, "CZ requires an operand");
            code.push_back(0xCC);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "CNC") {
            if (operands.size() < 1) throwAt(lineNum, "CNC requires an operand");
            code.push_back(0xD4);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "CC") {
            if (operands.size() < 1) throwAt(lineNum, "CC requires an operand");
            code.push_back(0xDC);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "CPO") {
            if (operands.size() < 1) throwAt(lineNum, "CPO requires an operand");
            code.push_back(0xE4);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "CPE") {
            if (operands.size() < 1) throwAt(lineNum, "CPE requires an operand");
            code.push_back(0xEC);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "LHLX") { warn8085Only(lineNum, "LHLX"); code.push_back(0xED); }
        else if (upperMnemonic == "CP") {
            if (operands.size() < 1) throwAt(lineNum, "CP requires an operand");
            code.push_back(0xF4);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "CM") {
            if (operands.size() < 1) throwAt(lineNum, "CM requires an operand");
            code.push_back(0xFC);
            string extrnSym;
            if (outputFormat_ == "obj" && isSingleExtrnRef(operands, extrnSym)) {
                relocations_.push_back({currentSection_, currentAddress + (unsigned int)code.size(), 2, extrnSym});
                code.push_back(0);
                code.push_back(0);
            } else {
                int addr = evaluateExpression(operands, lineNum);
                code.push_back(addr & 0xFF);
                code.push_back((addr >> 8) & 0xFF);
                checkAddr16(addr, lineNum, true);
            }
        }
        else if (upperMnemonic == "RNZ") { code.push_back(0xC0); }
        else if (upperMnemonic == "RZ")  { code.push_back(0xC8); }
        else if (upperMnemonic == "RNC") { code.push_back(0xD0); }
        else if (upperMnemonic == "RC")  { code.push_back(0xD8); }
        else if (upperMnemonic == "SHLX") { warn8085Only(lineNum, "SHLX"); code.push_back(0xD9); }
        else if (upperMnemonic == "RPO") { code.push_back(0xE0); }
        else if (upperMnemonic == "RPE") { code.push_back(0xE8); }
        else if (upperMnemonic == "RP")  { code.push_back(0xF0); }
        else if (upperMnemonic == "RM")  { code.push_back(0xF8); }
        else if (upperMnemonic == "PUSH") {
            if (operands.size() < 1) throwAt(lineNum, "PUSH requires an operand");
            int pairCode = getRegisterPairCode(operands[0]);
            if (pairCode < 0) throwAt(lineNum, "Invalid register pair");
            switch (pairCode) {
                case 0: code.push_back(0xC5); break;
                case 1: code.push_back(0xD5); break;
                case 2: code.push_back(0xE5); break;
                case 3: code.push_back(0xF5); break; // PSW
            }
        }
        else if (upperMnemonic == "POP") {
            if (operands.size() < 1) throwAt(lineNum, "POP requires an operand");
            int pairCode = getRegisterPairCode(operands[0]);
            if (pairCode < 0) throwAt(lineNum, "Invalid register pair");
            switch (pairCode) {
                case 0: code.push_back(0xC1); break;
                case 1: code.push_back(0xD1); break;
                case 2: code.push_back(0xE1); break;
                case 3: code.push_back(0xF1); break; // PSW
            }
        }
        else if (upperMnemonic == "STA") {
            if (operands.size() < 1) throwAt(lineNum, "STA requires an operand");
            int addr = evaluateExpression(operands, lineNum);
            code.push_back(0x32);
            code.push_back(addr & 0xFF);
            code.push_back((addr >> 8) & 0xFF);
            checkAddr16(addr, lineNum, true);
        }
        else if (upperMnemonic == "LDA") {
            if (operands.size() < 1) throwAt(lineNum, "LDA requires an operand");
            int addr = evaluateExpression(operands, lineNum);
            code.push_back(0x3A);
            code.push_back(addr & 0xFF);
            code.push_back((addr >> 8) & 0xFF);
            checkAddr16(addr, lineNum, true);
        }
        else if (upperMnemonic == "SHLD") {
            if (operands.size() < 1) throwAt(lineNum, "SHLD requires an operand");
            int addr = evaluateExpression(operands, lineNum);
            code.push_back(0x22);
            code.push_back(addr & 0xFF);
            code.push_back((addr >> 8) & 0xFF);
            checkAddr16(addr, lineNum, true);
        }
        else if (upperMnemonic == "LHLD") {
            if (operands.size() < 1) throwAt(lineNum, "LHLD requires an operand");
            int addr = evaluateExpression(operands, lineNum);
            code.push_back(0x2A);
            code.push_back(addr & 0xFF);
            code.push_back((addr >> 8) & 0xFF);
            checkAddr16(addr, lineNum, true);
        }
        else if (upperMnemonic == "IN") {
            if (operands.size() < 1) throwAt(lineNum, "IN requires an operand");
            int port = evaluateExpression(operands, lineNum);
            code.push_back(0xDB);
            code.push_back(port & 0xFF);
        }
        else if (upperMnemonic == "OUT") {
            if (operands.size() < 1) throwAt(lineNum, "OUT requires an operand");
            int port = evaluateExpression(operands, lineNum);
            code.push_back(0xD3);
            code.push_back(port & 0xFF);
        }
        else if (upperMnemonic == "RST") {
            if (operands.size() < 1) throwAt(lineNum, "RST requires an operand");
            int vec = evaluateExpression(operands, lineNum);
            if (vec < 0 || vec > 7) throwAt(lineNum, "RST vector must be 0-7");
            code.push_back(0xC7 + (vec << 3));
        }
        else {
            throwAt(lineNum, "Unknown instruction: " + mnemonic);
        }

        return code;
    }

    // Обработка директивы (equName задаётся для строки "имя EQU выражение")
    bool processDirective(const string& directive, const vector<string>& tokens, int lineNum, const string* equName = nullptr) {
        string upperDir = toUpper(directive);

        if (upperDir == "ORG") {
            if (tokens.empty()) throwAt(lineNum, "ORG requires an operand");
            int value = evaluateExpression(tokens, lineNum);
            currentAddress = value & 0xFFFF;
            sectionAddress_[currentSection_] = currentAddress;
            if (pass == 1) orgAddress = currentAddress;
            return true;
        }
        if (upperDir == "SECTION" || upperDir == "SEGMENT" || upperDir == ".CODE" || upperDir == ".DATA" || upperDir == ".BSS") {
            string name = "CODE";
            if (upperDir == "SECTION" || upperDir == "SEGMENT") {
                if (tokens.empty()) throwAt(lineNum, "SECTION requires a name");
                name = toUpper(tokens[0]);
            } else {
                if (upperDir == ".CODE") name = "CODE";
                else if (upperDir == ".DATA") name = "DATA";
                else name = "BSS";
            }
            sectionAddress_[currentSection_] = currentAddress;
            currentSection_ = name;
            if (sectionAddress_.find(name) == sectionAddress_.end()) {
                sectionAddress_[name] = 0;
                sectionOrder_.push_back(name);
            }
            currentAddress = sectionAddress_[name];
            return true;
        }
        if (upperDir == "ALIGN") {
            if (tokens.empty()) throwAt(lineNum, "ALIGN requires an operand");
            int align = evaluateExpression(tokens, lineNum);
            if (align <= 0 || (align & (align - 1)) != 0)
                throwAt(lineNum, "ALIGN must be a power of 2 (2, 4, 8, 16)");
            unsigned int mask = (unsigned int)align - 1;
            unsigned int next = (currentAddress + mask) & ~mask;
            if (next > currentAddress && pass == 2) {
                vector<unsigned char> pad(next - currentAddress, 0);
                sectionSegments_[currentSection_].push_back({currentAddress, pad});
                if (generateListing && listOn_) {
                    stringstream listingLine;
                    listingLine << hex << uppercase << setw(4) << setfill('0') << currentAddress << ": ";
                    listingLine << "(ALIGN " << dec << align << ")";
                    listing.push_back({listingLine.str(), lineNum});
                }
            }
            currentAddress = next;
            sectionAddress_[currentSection_] = currentAddress;
            return true;
        }
        else if (upperDir == "DB" || upperDir == "DEFB") {
            vector<unsigned char> data;
            for (const string& tok : tokens) {
                if (tok == ",") continue;
                if (tok.front() == '"' || tok.front() == '\'') {
                    string str = tok.substr(1, tok.length() - 2);
                    for (char c : str) data.push_back(static_cast<unsigned char>(c));
                } else {
                    int value = evaluateExpression({tok}, lineNum);
                    data.push_back(value & 0xFF);
                }
            }
            if (pass == 2) {
                sectionSegments_[currentSection_].push_back({currentAddress, data});
                if (generateListing && listOn_) {
                    stringstream listingLine;
                    listingLine << hex << uppercase << setw(4) << setfill('0') << currentAddress << ": ";
                    for (size_t i = 0; i < data.size() && i < 4; i++) {
                        listingLine << hex << setw(2) << setfill('0') << (int)data[i] << " ";
                    }
                    if (data.size() > 4) listingLine << "...";
                    listing.push_back({listingLine.str(), lineNum});
                }
            }
            currentAddress += data.size();
            sectionAddress_[currentSection_] = currentAddress;
            return true;
        }
        else if (upperDir == "DW" || upperDir == "DEFW") {
            vector<unsigned char> data;
            for (const string& tok : tokens) {
                if (tok == ",") continue;
                int value = evaluateExpression({tok}, lineNum);
                data.push_back(value & 0xFF);
                data.push_back((value >> 8) & 0xFF);
            }
            if (pass == 2) {
                sectionSegments_[currentSection_].push_back({currentAddress, data});
                if (generateListing && listOn_) {
                    stringstream listingLine;
                    listingLine << hex << uppercase << setw(4) << setfill('0') << currentAddress << ": ";
                    for (size_t i = 0; i < data.size() && i < 4; i++) {
                        listingLine << hex << setw(2) << setfill('0') << (int)data[i] << " ";
                    }
                    if (data.size() > 4) listingLine << "...";
                    listing.push_back({listingLine.str(), lineNum});
                }
            }
            currentAddress += data.size();
            sectionAddress_[currentSection_] = currentAddress;
            return true;
        }
        else if (upperDir == "DS" || upperDir == "DEFS") {
            if (tokens.empty()) throwAt(lineNum, "DS requires an operand");
            int count = evaluateExpression(tokens, lineNum);
            if (count < 0) throwAt(lineNum, "DS count cannot be negative");
            if (pass == 2) {
                vector<unsigned char> data(count, 0);
                sectionSegments_[currentSection_].push_back({currentAddress, data});
                if (generateListing && listOn_) {
                    stringstream listingLine;
                    listingLine << hex << uppercase << setw(4) << setfill('0') << currentAddress << ": ";
                    listingLine << "(reserves " << dec << count << " bytes)";
                    listing.push_back({listingLine.str(), lineNum});
                }
            }
            currentAddress += count;
            sectionAddress_[currentSection_] = currentAddress;
            return true;
        }
        else if (upperDir == "EQU") {
            if (!equName || equName->empty())
                throwAt(lineNum, "EQU requires a name (use: name EQU expression)");
            if (tokens.empty())
                throwAt(lineNum, "EQU requires an expression");
            int value = evaluateExpression(tokens, lineNum);
            unsigned int uval = value & 0xFFFF;
            if (equTable.count(*equName)) {
                if (pass == 1) throwAt(lineNum, "Redefinition of: " + *equName);
                return true;  // pass 2: уже определено на проходе 1
            }
            equTable[*equName] = uval;
            return true;
        }
        else if (upperDir == "END") {
            return false; // сигнал остановки
        }
        else if (upperDir == "PUBLIC" || upperDir == "GLOBAL") {
            for (const string& tok : tokens) {
                if (tok != "," && !tok.empty())
                    publicSymbols_.insert(tok);
            }
            return true;
        }
        else if (upperDir == "EXTRN" || upperDir == "EXTERN") {
            for (const string& tok : tokens) {
                if (tok != "," && !tok.empty())
                    extrnSymbols_.insert(tok);
            }
            return true;
        }
        else if (upperDir == ".LIST" || upperDir == "LIST") {
            listOn_ = true;
            return true;
        }
        else if (upperDir == ".NOLIST" || upperDir == "NOLIST") {
            listOn_ = false;
            return true;
        }
        else if (upperDir == ".TITLE" || upperDir == "TITLE") {
            listingTitle_.clear();
            for (size_t i = 0; i < tokens.size(); ++i) {
                if (i) listingTitle_ += " ";
                string t = tokens[i];
                if (t.size() >= 2 && (t.front() == '"' || t.front() == '\'') && t.back() == t.front())
                    t = t.substr(1, t.size() - 2);
                listingTitle_ += t;
            }
            return true;
        }
        else if (upperDir == ".PAGE" || upperDir == "PAGE") {
            if (pass == 2 && generateListing)
                listing.push_back({string("\x01", 1) + "PAGE", lineNum});
            return true;
        }
        else if (upperDir == ".ERROR" || upperDir == "ERROR") {
            string msg;
            for (size_t i = 1; i < tokens.size(); i++) {
                if (i > 1) msg += " ";
                string s = tokens[i];
                if (s.size() >= 2 && (s[0] == '"' || s[0] == '\'') && s.back() == s[0]) s = s.substr(1, s.size() - 2);
                msg += s;
            }
            throwAt(lineNum, "user error: " + (msg.empty() ? "error" : msg));
        }
        else if (upperDir == "EXITM") {
            return true;
        }
        else if (upperDir == "PROC") {
            procEndpBalance_++;
            return true;
        }
        else if (upperDir == "ENDP") {
            procEndpBalance_--;
            return true;
        }
        else if (upperDir == ".WARN" || upperDir == "WARN") {
            string msg;
            for (size_t i = 1; i < tokens.size(); i++) {
                if (i > 1) msg += " ";
                string s = tokens[i];
                if (s.size() >= 2 && (s[0] == '"' || s[0] == '\'') && s.back() == s[0]) s = s.substr(1, s.size() - 2);
                msg += s;
            }
            warn(lineNum, msg.empty() ? "warning" : msg);
            return true;
        }
        else {
            throwAt(lineNum, "Unknown directive: " + directive);
        }
        return true;
    }

    // Обработка строки (метки, инструкции, директивы)
    void processLine(const string& line, int lineNum) {
        string clean = cleanLine(line);
        if (clean.empty()) return;

        vector<string> tokens = tokenize(clean);
        if (tokens.empty()) return;

        size_t idx = 0;
        string labelFromColon;  // если была метка с двоеточием

        // Проверка на метку с двоеточием
        if (tokens[idx].back() == ':') {
            labelFromColon = tokens[idx].substr(0, tokens[idx].length() - 1);
            idx++;
            if (pass == 1 && labelFromColon.empty() == false) {
                // Для "LABEL: EQU expr" не добавляем в symbolTable — это константа
                bool isEqu = (idx < tokens.size() && toUpper(tokens[idx]) == "EQU");
                if (labelFromColon == "@F" || labelFromColon == "@B") {
                    atF_list_.push_back({currentSourceFile_, lineNum, currentSection_, currentAddress});
                } else if (!isEqu) {
                    if (pass == 1 && symbolTable.find(labelFromColon) != symbolTable.end())
                        throwAt(lineNum, "Duplicate label: " + labelFromColon);
                    unsigned int addr = (pass == 2 && sectionStart_.count(currentSection_))
                        ? (sectionStart_[currentSection_] + currentAddress) : 0u;
                    symbolTable[labelFromColon] = {labelFromColon, addr, currentSection_, currentAddress, true, {}, lineNum};
                }
            }
            if (idx >= tokens.size()) return;
        }

        string first = toUpper(tokens[idx]);

        if (idx + 1 < tokens.size() && (toUpper(tokens[idx + 1]) == "PROC" || toUpper(tokens[idx + 1]) == "ENDP"))
            return;

        // Строка вида "имя EQU выражение" или "LABEL: EQU выражение"
        if (first == "EQU") {
            string equNameToUse = labelFromColon.empty() ? tokens[0] : labelFromColon;
            vector<string> operands(tokens.begin() + idx + 1, tokens.end());
            processDirective("EQU", operands, lineNum, &equNameToUse);
            return;
        }
        if (tokens.size() >= 2 && idx == 0 && toUpper(tokens[1]) == "EQU") {
            string equNameToUse = tokens[0];
            vector<string> operands(tokens.begin() + 2, tokens.end());
            processDirective("EQU", operands, lineNum, &equNameToUse);
            return;
        }

        string structInstLabel;
        string structInstType;
        if (!labelFromColon.empty() && idx < tokens.size() && toUpper(tokens[idx]) == "STRUCT" && idx + 1 < tokens.size()) {
            structInstLabel = labelFromColon;
            structInstType = tokens[idx + 1];
        } else if (tokens.size() >= 3 && toUpper(tokens[1]) == "STRUCT") {
            structInstLabel = tokens[0];
            structInstType = tokens[2];
        }
        if (!structInstType.empty()) {
            int sz = getStructSize(structInstType);
            if (sz <= 0) throwAt(lineNum, "Unknown structure: " + structInstType);
            if (pass == 1) {
                if (symbolTable.find(structInstLabel) != symbolTable.end())
                    throwAt(lineNum, "Duplicate label: " + structInstLabel);
                symbolTable[structInstLabel] = {structInstLabel, 0u, currentSection_, currentAddress, true, {}, lineNum};
            }
            if (pass == 2) {
                vector<unsigned char> z((size_t)sz, 0);
                sectionSegments_[currentSection_].push_back({currentAddress, z});
                if (generateListing && listOn_) {
                    stringstream listingLine;
                    listingLine << hex << uppercase << setw(4) << setfill('0') << currentAddress
                                << ": (STRUCT " << structInstType << " " << dec << sz << " bytes) ; " << line;
                    listing.push_back({listingLine.str(), lineNum});
                }
            }
            currentAddress += (unsigned int)sz;
            sectionAddress_[currentSection_] = currentAddress;
            return;
        }

        // Проверка на директиву
        if (first == "ORG" || first == "DB" || first == "DW" || first == "DS" ||
            first == "DEFB" || first == "DEFW" || first == "DEFS" || first == "END" ||
            first == "PUBLIC" || first == "GLOBAL" || first == "EXTRN" || first == "EXTERN" ||
            first == "SECTION" || first == "SEGMENT" || first == ".CODE" || first == ".DATA" || first == ".BSS" ||
            first == "ALIGN" ||
            first == ".LIST" || first == "LIST" || first == ".NOLIST" || first == "NOLIST" ||
            first == ".TITLE" || first == "TITLE" || first == ".PAGE" || first == "PAGE" ||
            first == ".ERROR" || first == "ERROR" || first == ".WARN" || first == "WARN" ||
            first == "EXITM" || first == "PROC" || first == "ENDP") {
            vector<string> operands(tokens.begin() + idx + 1, tokens.end());
            if (!processDirective(first, operands, lineNum))
                return; // END
        } else {
            // Инструкция
            string mnemonic = tokens[idx];
            vector<string> operands(tokens.begin() + idx + 1, tokens.end());
            operands.erase(remove_if(operands.begin(), operands.end(),
                [](const string& s){ return s == ","; }), operands.end());

            vector<string> z80Lines;
            if (tryExpandZ80Block(toUpper(mnemonic), operands, z80Lines, lineNum)) {
                for (const string& pline : z80Lines)
                    processLine(pline, lineNum);
                return;
            }

            string pseudoMn;
            vector<string> pseudoOps;
            if (tryExpandPseudo(mnemonic, operands, pseudoMn, pseudoOps)) {
                mnemonic = pseudoMn;
                operands = pseudoOps;
            } else {
                string canonical = resolveMnemonicSynonym(toUpper(mnemonic));
                if (!canonical.empty()) mnemonic = canonical; else mnemonic = toUpper(mnemonic);
            }

            vector<unsigned char> code;
            try {
                code = generateInstruction(mnemonic, operands, lineNum);
            } catch (const exception& e) {
                throw runtime_error(srcLocMsg(lineNum, e.what()));
            }

            if (pass == 2) {
                sectionSegments_[currentSection_].push_back({currentAddress, code});
                if (generateListing && listOn_) {
                    stringstream listingLine;
                    listingLine << hex << uppercase << setw(4) << setfill('0') << currentAddress << ": ";
                    for (unsigned char byte : code) {
                        listingLine << hex << setw(2) << setfill('0') << (int)byte << " ";
                    }
                    listingLine << " ; " << line;
                    listing.push_back({listingLine.str(), lineNum});
                }
            }
            currentAddress += code.size();
            sectionAddress_[currentSection_] = currentAddress;
        }
    }

public:
    Assembler() : macroInvocationCounter_(0), currentAddress(0), orgAddress(0), pass(1), generateListing(false), verbose(false), listOn_(true), listingTitle_(""), outputFormat_("bin"), warnLevel_(0), werror_(false), cpuMode_("8085"), procEndpBalance_(0), ldirPseudoCounter_(0) {
        initInstructionSet();
    }

    // Основной метод ассемблирования (с препроцессором)
    bool assemble(const string& inputFile, const string& outputFile, bool doListing = false,
                  const vector<string>& includePaths = vector<string>()) {
        generateListing = doListing;
        currentSourceFile_ = inputFile;

        // Шаг 1: Препроцессинг
        MacroProcessor macroProc;
        string error;
        string tempFile = inputFile + ".tmp";
        if (!macroProc.process(inputFile, tempFile, error, includePaths)) {
            cerr << "Preprocessor error: " << error << endl;
            return false;
        }

        // Первый проход
        pass = 1;
        currentAddress = 0;
        orgAddress = 0;
        symbolTable.clear();
        equTable.clear();
        asmMacros_.clear();
        structDefs_.clear();
        atF_list_.clear();
        procEndpBalance_ = 0;
        ldirPseudoCounter_ = 0;
        if (!collectStructDefs(tempFile)) {
            cerr << "Error: Cannot read temporary file for STRUCT definitions" << endl;
            remove(tempFile.c_str());
            return false;
        }
        macroInvocationCounter_ = 0;
        codeSegments.clear();
        listing.clear();
        publicSymbols_.clear();
        extrnSymbols_.clear();
        currentSection_ = "CODE";
        sectionAddress_.clear();
        sectionAddress_["CODE"] = 0;
        sectionSegments_.clear();
        sectionOrder_.clear();
        sectionOrder_.push_back("CODE");
        sectionSize_.clear();
        sectionStart_.clear();

        ifstream inFile(tempFile);
        if (!inFile) {
            cerr << "Error: Cannot open temporary file " << tempFile << endl;
            return false;
        }

        deque<string> lineQueue;
        bool definingMacro = false;
        string macroName;
        vector<string> macroParams;
        vector<string> macroBody;
        bool reptCollecting = false;
        int reptCount = 0;
        int reptNesting = 0;
        vector<string> reptBody;
        const int MAX_REPT_DEPTH = 4;
        vector<pair<bool, bool>> asmIfStack;
        bool asmSkipping = false;
        bool structSkipping = false;

        string line;
        int lineNum = 0;
        int nextSourceLine = 1;
        try {
            while (true) {
                if (!lineQueue.empty()) {
                    line = lineQueue.front();
                    lineQueue.pop_front();
                } else if (!getline(inFile, line)) {
                    break;
                } else {
                    lineNum++;
                }

                if (line.size() >= 6 && line.compare(0, 6, "#line ") == 0) {
                    size_t pos = 6;
                    while (pos < line.size() && line[pos] == ' ') pos++;
                    size_t numEnd = pos;
                    while (numEnd < line.size() && isdigit(line[numEnd])) numEnd++;
                    if (numEnd > pos) {
                        nextSourceLine = stoi(line.substr(pos, numEnd - pos));
                        pos = numEnd;
                        while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) pos++;
                        if (pos < line.size() && line[pos] == '"') {
                            size_t pathStart = pos + 1;
                            size_t pathEnd = pathStart;
                            while (pathEnd < line.size() && line[pathEnd] != '"') pathEnd++;
                            if (pathEnd < line.size())
                                currentSourceFile_ = line.substr(pathStart, pathEnd - pathStart);
                        }
                    }
                    continue;
                }

                if (definingMacro) {
                    if (isEndmLine(line)) {
                        if (pass == 1 && !macroName.empty())
                            asmMacros_[toUpper(macroName)] = { macroParams, macroBody };
                        definingMacro = false;
                    } else {
                        macroBody.push_back(line);
                    }
                    continue;
                }

                if (reptCollecting) {
                    string cleanR = cleanLine(line);
                    vector<string> tokR = tokenize(cleanR);
                    size_t idxR = 0;
                    if (idxR < tokR.size() && tokR[idxR].back() == ':') idxR++;
                    string firstR = (idxR < tokR.size()) ? toUpper(tokR[idxR]) : "";
                    if (firstR == "ENDR" || firstR == "ENDM") {
                        reptNesting--;
                        if (reptNesting == 0) {
                            for (int i = reptCount - 1; i >= 0; i--) {
                                string iStr = to_string(i);
                                for (int j = (int)reptBody.size() - 1; j >= 0; j--) {
                                    string s = reptBody[j];
                                    size_t pos = 0;
                                    while ((pos = s.find("\\@", pos)) != string::npos) {
                                        s.replace(pos, 2, iStr);
                                        pos += iStr.size();
                                    }
                                    lineQueue.push_front(s);
                                }
                            }
                            reptCollecting = false;
                        } else {
                            reptBody.push_back(line);
                        }
                    } else if (isReptLine(line, idxR)) {
                        if (reptNesting >= MAX_REPT_DEPTH)
                            throw runtime_error(srcLocMsg(nextSourceLine, "REPT nesting exceeds " + to_string(MAX_REPT_DEPTH)));
                        reptNesting++;
                        reptBody.push_back(line);
                    } else {
                        reptBody.push_back(line);
                    }
                    continue;
                }

                string clean = cleanLine(line);
                if (clean.empty()) {
                    processLine(line, nextSourceLine);
                    nextSourceLine++;
                    continue;
                }
                vector<string> tokens = tokenize(clean);
                if (tokens.empty()) {
                    processLine(line, nextSourceLine);
                    nextSourceLine++;
                    continue;
                }
                size_t idx = 0;
                if (tokens[idx].back() == ':') idx++;
                if (idx >= tokens.size()) {
                    processLine(line, nextSourceLine);
                    nextSourceLine++;
                    continue;
                }
                string first = toUpper(tokens[idx]);

                if (first == "IF") {
                    vector<string> exprTokens(tokens.begin() + (int)idx + 1, tokens.end());
                    int val = evaluateExpression(exprTokens, nextSourceLine);
                    bool cond = (val != 0);
                    asmIfStack.push_back({cond, cond});
                    asmSkipping = asmSkipping || !cond;
                    continue;
                }
                if (first == "ELSE") {
                    if (asmIfStack.empty())
                        throw runtime_error(srcLocMsg(nextSourceLine, "ELSE without matching IF"));
                    bool& satisfied = asmIfStack.back().second;
                    bool& active = asmIfStack.back().first;
                    if (!satisfied) {
                        active = true;
                        asmSkipping = false;
                        for (size_t k = 0; k + 1 < asmIfStack.size(); k++)
                            if (!asmIfStack[k].first) { asmSkipping = true; break; }
                    } else {
                        active = false;
                        asmSkipping = true;
                    }
                    satisfied = true;
                    continue;
                }
                if (first == "ENDIF") {
                    if (asmIfStack.empty())
                        throw runtime_error(srcLocMsg(nextSourceLine, "ENDIF without matching IF"));
                    asmIfStack.pop_back();
                    asmSkipping = false;
                    for (const auto& p : asmIfStack)
                        if (!p.first) { asmSkipping = true; break; }
                    continue;
                }
                if (asmSkipping) continue;

                if (first == "STRUCT" && idx + 1 < tokens.size()) {
                    structSkipping = true;
                    continue;
                }
                if (structSkipping) {
                    if (isEndsLine(line)) structSkipping = false;
                    continue;
                }

                if (first == "MACRO") {
                    string name;
                    vector<string> params;
                    if (isMacroDirective(line, name, params)) {
                        definingMacro = true;
                        macroName = name;
                        macroParams = params;
                        macroBody.clear();
                    }
                    continue;
                }
                // "name MACRO arg1, arg2" — определение макроса
                if (idx + 1 < tokens.size() && toUpper(tokens[idx + 1]) == "MACRO") {
                    macroName = tokens[idx];
                    macroParams.clear();
                    for (size_t i = idx + 2; i < tokens.size(); i++) {
                        if (tokens[i] != ",") macroParams.push_back(tokens[i]);
                    }
                    definingMacro = true;
                    macroBody.clear();
                    continue;
                }

                if (isMacro(first)) {
                    string mname;
                    vector<string> args;
                    if (getMacroInvocation(line, idx, mname, args)) {
                        vector<string> expanded = expandMacro(mname, args, nextSourceLine);
                        for (auto it = expanded.rbegin(); it != expanded.rend(); ++it)
                            lineQueue.push_front(*it);
                    }
                    continue;
                }

                if (first == "REPT" || first == "REPEAT" || first == "DUP") {
                    vector<string> exprTokens(tokens.begin() + (int)idx + 1, tokens.end());
                    reptCount = evaluateExpression(exprTokens, nextSourceLine);
                    if (reptCount < 0) reptCount = 0;
                    reptCollecting = true;
                    reptNesting = 1;
                    reptBody.clear();
                    continue;
                }

                if (first == "IRP") {
                    expandIrp(tokens, idx, inFile, line, lineNum, lineQueue, nextSourceLine);
                    continue;
                }
                if (first == "IRPC") {
                    expandIrpc(tokens, idx, inFile, line, lineNum, lineQueue, nextSourceLine);
                    continue;
                }

                processLine(line, nextSourceLine);
                nextSourceLine++;
            }
        } catch (const exception& e) {
            cerr << "Error in pass 1: " << e.what() << endl;
            inFile.close();
            remove(tempFile.c_str());
            return false;
        }
        inFile.close();

        for (const string& name : sectionOrder_) {
            unsigned int sz = 0;
            for (const auto& seg : sectionSegments_[name])
                sz = max(sz, seg.first + (unsigned int)seg.second.size());
            sectionSize_[name] = sz;
        }

        // Второй проход
        pass = 2;
        relocations_.clear();
        currentAddress = 0;
        orgAddress = 0;
        macroInvocationCounter_ = 0;
        ldirPseudoCounter_ = 0;
        codeSegments.clear();
        listing.clear();
        currentSection_ = "CODE";
        sectionAddress_.clear();
        for (const string& name : sectionOrder_)
            sectionAddress_[name] = 0;
        sectionSegments_.clear();
        unsigned int pos = 0;
        for (const string& name : sectionOrder_) {
            sectionStart_[name] = pos;
            pos += sectionSize_[name];
        }

        inFile.open(tempFile);
        lineNum = 0;
        nextSourceLine = 1;
        deque<string> lineQueue2;
        definingMacro = false;
        macroName.clear();
        macroParams.clear();
        macroBody.clear();
        reptCollecting = false;
        reptCount = 0;
        reptNesting = 0;
        reptBody.clear();
        asmIfStack.clear();
        asmSkipping = false;
        bool structSkipping2 = false;
        try {
            while (true) {
                if (!lineQueue2.empty()) {
                    line = lineQueue2.front();
                    lineQueue2.pop_front();
                } else if (!getline(inFile, line)) {
                    break;
                } else {
                    lineNum++;
                }
                if (line.size() >= 6 && line.compare(0, 6, "#line ") == 0) {
                    size_t pos = 6;
                    while (pos < line.size() && line[pos] == ' ') pos++;
                    size_t numEnd = pos;
                    while (numEnd < line.size() && isdigit(line[numEnd])) numEnd++;
                    if (numEnd > pos) {
                        nextSourceLine = stoi(line.substr(pos, numEnd - pos));
                        pos = numEnd;
                        while (pos < line.size() && (line[pos] == ' ' || line[pos] == '\t')) pos++;
                        if (pos < line.size() && line[pos] == '"') {
                            size_t pathStart = pos + 1;
                            size_t pathEnd = pathStart;
                            while (pathEnd < line.size() && line[pathEnd] != '"') pathEnd++;
                            if (pathEnd < line.size())
                                currentSourceFile_ = line.substr(pathStart, pathEnd - pathStart);
                        }
                    }
                    continue;
                }
                if (definingMacro) {
                    if (isEndmLine(line)) {
                        definingMacro = false;
                    } else {
                        macroBody.push_back(line);
                    }
                    continue;
                }
                if (reptCollecting) {
                    string cleanR = cleanLine(line);
                    vector<string> tokR = tokenize(cleanR);
                    size_t idxR = 0;
                    if (idxR < tokR.size() && tokR[idxR].back() == ':') idxR++;
                    string firstR = (idxR < tokR.size()) ? toUpper(tokR[idxR]) : "";
                    if (firstR == "ENDR" || firstR == "ENDM") {
                        reptNesting--;
                        if (reptNesting == 0) {
                            for (int i = reptCount - 1; i >= 0; i--) {
                                string iStr = to_string(i);
                                for (int j = (int)reptBody.size() - 1; j >= 0; j--) {
                                    string s = reptBody[j];
                                    size_t pos = 0;
                                    while ((pos = s.find("\\@", pos)) != string::npos) {
                                        s.replace(pos, 2, iStr);
                                        pos += iStr.size();
                                    }
                                    lineQueue2.push_front(s);
                                }
                            }
                            reptCollecting = false;
                        } else {
                            reptBody.push_back(line);
                        }
                    } else if (isReptLine(line, idxR)) {
                        if (reptNesting >= MAX_REPT_DEPTH)
                            throw runtime_error(srcLocMsg(nextSourceLine, "REPT nesting exceeds " + to_string(MAX_REPT_DEPTH)));
                        reptNesting++;
                        reptBody.push_back(line);
                    } else {
                        reptBody.push_back(line);
                    }
                    continue;
                }
                string clean = cleanLine(line);
                if (clean.empty()) {
                    processLine(line, nextSourceLine);
                    nextSourceLine++;
                    continue;
                }
                vector<string> tokens = tokenize(clean);
                if (tokens.empty()) {
                    processLine(line, nextSourceLine);
                    nextSourceLine++;
                    continue;
                }
                size_t idx = 0;
                if (tokens[idx].back() == ':') idx++;
                if (idx >= tokens.size()) {
                    processLine(line, nextSourceLine);
                    nextSourceLine++;
                    continue;
                }
                string first = toUpper(tokens[idx]);
                if (first == "IF") {
                    vector<string> exprTokens(tokens.begin() + (int)idx + 1, tokens.end());
                    int val = evaluateExpression(exprTokens, nextSourceLine);
                    bool cond = (val != 0);
                    asmIfStack.push_back({cond, cond});
                    asmSkipping = asmSkipping || !cond;
                    continue;
                }
                if (first == "ELSE") {
                    if (asmIfStack.empty())
                        throw runtime_error(srcLocMsg(nextSourceLine, "ELSE without matching IF"));
                    bool& satisfied = asmIfStack.back().second;
                    bool& active = asmIfStack.back().first;
                    if (!satisfied) {
                        active = true;
                        asmSkipping = false;
                        for (size_t k = 0; k + 1 < asmIfStack.size(); k++)
                            if (!asmIfStack[k].first) { asmSkipping = true; break; }
                    } else {
                        active = false;
                        asmSkipping = true;
                    }
                    satisfied = true;
                    continue;
                }
                if (first == "ENDIF") {
                    if (asmIfStack.empty())
                        throw runtime_error(srcLocMsg(nextSourceLine, "ENDIF without matching IF"));
                    asmIfStack.pop_back();
                    asmSkipping = false;
                    for (const auto& p : asmIfStack)
                        if (!p.first) { asmSkipping = true; break; }
                    continue;
                }
                if (asmSkipping) continue;
                if (first == "STRUCT" && idx + 1 < tokens.size()) {
                    structSkipping2 = true;
                    continue;
                }
                if (structSkipping2) {
                    if (isEndsLine(line)) structSkipping2 = false;
                    continue;
                }
                if (first == "MACRO") {
                    string name;
                    vector<string> params;
                    if (isMacroDirective(line, name, params)) {
                        definingMacro = true;
                        macroName = name;
                        macroParams = params;
                        macroBody.clear();
                    }
                    continue;
                }
                if (idx + 1 < tokens.size() && toUpper(tokens[idx + 1]) == "MACRO") {
                    macroName = tokens[idx];
                    macroParams.clear();
                    for (size_t i = idx + 2; i < tokens.size(); i++) {
                        if (tokens[i] != ",") macroParams.push_back(tokens[i]);
                    }
                    definingMacro = true;
                    macroBody.clear();
                    continue;
                }
                if (isMacro(first)) {
                    string mname;
                    vector<string> args;
                    if (getMacroInvocation(line, idx, mname, args)) {
                        vector<string> expanded = expandMacro(mname, args, nextSourceLine);
                        for (auto it = expanded.rbegin(); it != expanded.rend(); ++it)
                            lineQueue2.push_front(*it);
                    }
                    continue;
                }
                if (first == "REPT" || first == "REPEAT" || first == "DUP") {
                    vector<string> exprTokens(tokens.begin() + (int)idx + 1, tokens.end());
                    reptCount = evaluateExpression(exprTokens, nextSourceLine);
                    if (reptCount < 0) reptCount = 0;
                    reptCollecting = true;
                    reptNesting = 1;
                    reptBody.clear();
                    continue;
                }
                if (first == "IRP") {
                    expandIrp(tokens, idx, inFile, line, lineNum, lineQueue2, nextSourceLine);
                    continue;
                }
                if (first == "IRPC") {
                    expandIrpc(tokens, idx, inFile, line, lineNum, lineQueue2, nextSourceLine);
                    continue;
                }
                processLine(line, nextSourceLine);
                nextSourceLine++;
            }
        } catch (const exception& e) {
            cerr << "Error in pass 2: " << e.what() << endl;
            inFile.close();
            remove(tempFile.c_str());
            return false;
        }
        inFile.close();

        // Удаляем временный файл
        remove(tempFile.c_str());

        // Объединяем секции в образ (порядок sectionOrder_)
        map<string, vector<unsigned char>> sectionDataForObj;
        vector<unsigned char> image;
        for (const string& name : sectionOrder_) {
            vector<pair<unsigned int, vector<unsigned char>>>& segs = sectionSegments_[name];
            sort(segs.begin(), segs.end(),
                [](const pair<unsigned int, vector<unsigned char>>& a,
                   const pair<unsigned int, vector<unsigned char>>& b) {
                    return a.first < b.first;
                });
            unsigned int base = sectionStart_[name];
            vector<unsigned char> secData;
            unsigned int curPos = 0;
            for (const auto& seg : segs) {
                unsigned int addr = base + seg.first;
                const vector<unsigned char>& data = seg.second;
                if (addr > curPos) {
                    for (unsigned int i = curPos; i < addr; i++) secData.push_back(0);
                    curPos = addr;
                }
                for (unsigned char b : data) secData.push_back(b);
                curPos += data.size();
            }
            sectionDataForObj[name] = secData;
            if (outputFormat_ != "obj")
                for (unsigned char b : secData) image.push_back(b);
        }
        if (outputFormat_ == "obj") {
            for (const string& name : sectionOrder_)
                for (unsigned char b : sectionDataForObj[name]) image.push_back(b);
        }

        for (const string& name : publicSymbols_) {
            if (!symbolTable.count(name) && !equTable.count(name)) {
                cerr << "Error: PUBLIC symbol '" << name << "' is not defined" << endl;
                return false;
            }
        }

        if (warnLevel_ >= 1) {
            if (procEndpBalance_ != 0)
                warn(0, "PROC/ENDP mismatch: " + to_string(procEndpBalance_) + " unclosed PROC(s)");
            for (const auto& p : symbolTable) {
                const string& name = p.first;
                const Label& lb = p.second;
                if (lb.references.empty() && !publicSymbols_.count(name))
                    warn(lb.definitionLine, "unused label '" + name + "'");
            }
        }

        ofstream outFile;
        if (outputFormat_ == "obj") {
            outFile.open(outputFile, ios::binary);
            if (!outFile) {
                cerr << "Error: Cannot create output file " << outputFile << endl;
                return false;
            }
            auto writeLe16 = [&outFile](unsigned int v) {
                outFile.put((char)(v & 0xFF));
                outFile.put((char)((v >> 8) & 0xFF));
            };
            outFile.put((char)0x80);
            outFile.put((char)0x00);
            outFile.put((char)2);  // version 2: per-section loadAddr
            unsigned int numSections = (unsigned int)sectionOrder_.size();
            writeLe16(numSections);
            for (const string& name : sectionOrder_) {
                const vector<unsigned char>& data = sectionDataForObj[name];
                unsigned int sz = (unsigned int)data.size();
                string nameCopy = name;
                if (nameCopy.size() > 255) nameCopy.resize(255);
                outFile.put((char)nameCopy.size());
                outFile.write(nameCopy.data(), nameCopy.size());
                unsigned int loadAddr = sectionStart_.count(name) ? sectionStart_[name] : 0u;
                writeLe16(loadAddr);
                writeLe16(sz);
                outFile.write(reinterpret_cast<const char*>(data.data()), sz);
            }
            vector<pair<string, pair<unsigned int, unsigned int>>> symList;  // name, (sectionIdx, offset), flags in separate
            map<string, int> sectionIndex;
            for (size_t i = 0; i < sectionOrder_.size(); i++)
                sectionIndex[sectionOrder_[i]] = (int)i;
            for (const string& name : publicSymbols_) {
                if (symbolTable.count(name)) {
                    const Label& lb = symbolTable[name];
                    int secIdx = sectionIndex.count(lb.section) ? sectionIndex[lb.section] : 0;
                    symList.push_back({name, {(unsigned int)secIdx, lb.offset}});
                }
            }
            for (const string& name : extrnSymbols_)
                symList.push_back({name, {0xFFFF, 0}});  // extern: section 0xFFFF, offset 0
            writeLe16((unsigned int)symList.size());
            for (const auto& p : symList) {
                const string& name = p.first;
                unsigned int secIdx = p.second.first;
                unsigned int off = p.second.second;
                bool isExtern = (secIdx == 0xFFFF);
                if (name.size() > 255) {
                    outFile.put((char)255);
                    outFile.write(name.data(), 255);
                } else {
                    outFile.put((char)name.size());
                    outFile.write(name.data(), name.size());
                }
                writeLe16(secIdx);
                writeLe16(off);
                outFile.put((char)(isExtern ? 2 : 1));  // 1=public, 2=extern
            }
            writeLe16((unsigned int)relocations_.size());
            for (const auto& r : relocations_) {
                int secIdx = sectionIndex.count(r.section) ? sectionIndex[r.section] : 0;
                writeLe16((unsigned int)secIdx);
                writeLe16(r.offset);
                outFile.put((char)(r.length & 0xFF));
                string sym = r.symbol;
                if (sym.size() > 255) sym.resize(255);
                outFile.put((char)sym.size());
                outFile.write(sym.data(), sym.size());
            }
        } else if (outputFormat_ == "hex") {
            outFile.open(outputFile, ios::out);
            if (!outFile) {
                cerr << "Error: Cannot create output file " << outputFile << endl;
                return false;
            }
            const int recSize = 16;
            for (size_t i = 0; i < image.size(); i += recSize) {
                int len = min((size_t)recSize, image.size() - i);
                unsigned int addr = orgAddress + (unsigned int)i;
                int sum = len + (addr >> 8) + (addr & 0xFF) + 0;
                outFile << ':';
                outFile << hex << uppercase << setw(2) << setfill('0') << len;
                outFile << setw(4) << setfill('0') << addr;
                outFile << "00";
                for (int j = 0; j < len; j++) {
                    unsigned char b = image[i + j];
                    outFile << setw(2) << setfill('0') << (int)b;
                    sum += b;
                }
                outFile << setw(2) << setfill('0') << (((-sum) & 0xFF)) << endl;
            }
            outFile << ":00000001FF" << endl;
        } else {
            outFile.open(outputFile, ios::binary);
            if (!outFile) {
                cerr << "Error: Cannot create output file " << outputFile << endl;
                return false;
            }
            outFile.write(reinterpret_cast<const char*>(image.data()), image.size());
        }
        outFile.close();

        if (verbose) {
            cout << "Assembly successful!" << endl;
            cout << "Output file: " << outputFile << endl;
            cout << "Code size: " << image.size() << " bytes" << endl;
            cout << "Start address: 0x" << hex << orgAddress << endl;
            cout << "End address: 0x" << hex << (orgAddress + image.size()) << endl;
            cout << "Number of labels: " << symbolTable.size() << endl;
        }

        return true;
    }

    // Генерация файла листинга (если требуется)
    void generateListingFile(const string& listingFile) {
        ofstream lstFile(listingFile);
        if (!lstFile) {
            cerr << "Error: Cannot create listing file " << listingFile << endl;
            return;
        }
        if (!listingTitle_.empty())
            lstFile << listingTitle_ << endl << endl;

        lstFile << "Assembler Listing" << endl;
        lstFile << "=================" << endl << endl;

        sort(listing.begin(), listing.end(),
            [](const pair<string, int>& a, const pair<string, int>& b) {
                return a.second < b.second;
            });

        for (const auto& entry : listing) {
            if (entry.first.size() > 0 && (unsigned char)entry.first[0] == 0x01)
                lstFile << "----------" << endl;
            else
                lstFile << entry.first << endl;
        }

        lstFile << endl << "Symbol Table:" << endl;
        lstFile << "=============" << endl;
        for (const auto& sym : symbolTable) {
            lstFile << hex << uppercase << setw(4) << setfill('0') << sym.second.address
                    << "  " << sym.first << endl;
        }

        lstFile.close();
    }

    void generateMapFile(const string& mapFile) {
        ofstream mf(mapFile);
        if (!mf) {
            cerr << "Error: Cannot create MAP file " << mapFile << endl;
            return;
        }
        mf << "; MAP: symbols and addresses" << endl;
        for (const auto& sym : symbolTable) {
            mf << hex << uppercase << setw(4) << setfill('0') << sym.second.address
               << "  " << sym.first << endl;
        }
        for (const auto& equ : equTable) {
            mf << hex << uppercase << setw(4) << setfill('0') << equ.second
               << "  " << equ.first << " (EQU)" << endl;
        }
        mf.close();
    }

    void generateLabelsFile(const string& labelsFile) {
        ofstream lf(labelsFile);
        if (!lf) {
            cerr << "Error: Cannot create labels file " << labelsFile << endl;
            return;
        }
        for (const auto& sym : symbolTable) {
            lf << hex << uppercase << setw(4) << setfill('0') << sym.second.address
               << " " << sym.first << endl;
        }
        lf.close();
    }

    void setVerbose(bool v) { verbose = v; }
    void setOutputFormat(const string& fmt) {
        if (fmt == "hex") outputFormat_ = "hex";
        else if (fmt == "obj") outputFormat_ = "obj";
        else outputFormat_ = "bin";
    }
    void setWarnLevel(int w) { warnLevel_ = w; }
    void setWerror(bool e) { werror_ = e; }
    void setCpuMode(const string& cpu) { cpuMode_ = (cpu == "8080") ? "8080" : "8085"; }
};

// ----------------------------------------------------------------------
// Главная функция
// ----------------------------------------------------------------------
int main(int argc, char* argv[]) {
    if (argc < 3) {
        cout << "i8080 Assembler with Macros v1.0" << endl;
        cout << "Usage: asm580 input.asm output.bin [options]" << endl;
        cout << "Options:" << endl;
        cout << "  -l <file>    Generate listing file" << endl;
        cout << "  -v           Verbose output" << endl;
        cout << "  -h           Show this help" << endl;
        return 1;
    }

    string inputFile = argv[1];
    string outputFile = argv[2];
    string listingFile;
    string mapFile;
    string labelsFile;
    string outputFormat = "bin";
    string cpuMode = "8085";
    bool verbose = false;
    bool generateListing = false;
    int warnLevel = 0;
    bool werror = false;
    vector<string> includePaths;

    for (int i = 3; i < argc; ++i) {
        string arg = argv[i];
        if (arg == "-l" && i + 1 < argc) {
            listingFile = argv[++i];
            generateListing = true;
        } else if (arg == "-I" && i + 1 < argc) {
            includePaths.push_back(argv[++i]);
        } else if (arg == "-m" && i + 1 < argc) {
            mapFile = argv[++i];
        } else if (arg == "-L" && i + 1 < argc) {
            labelsFile = argv[++i];
        } else if (arg == "-f" && i + 1 < argc) {
            outputFormat = argv[++i];
        } else if (arg == "-cpu" && i + 1 < argc) {
            string cpu = argv[++i];
            if (cpu == "8080" || cpu == "8085") cpuMode = cpu;
        } else if (arg == "-W") {
            warnLevel = 1;
        } else if (arg == "-Werror") {
            werror = true;
        } else if (arg == "-v") {
            verbose = true;
        } else if (arg == "-h") {
            cout << "i8080/8085 Assembler with Macros" << endl;
            cout << "Supports all i8080/8085 instructions and preprocessor directives." << endl;
            cout << "Directives: ORG, DB/DEFB, DW/DEFW, DS/DEFS, EQU, END, PUBLIC/GLOBAL, EXTRN/EXTERN, SECTION/SEGMENT/.CODE/.DATA/.BSS, ALIGN, MACRO/ENDM/EXITM, LOCAL, REPT/ENDR, IRP/IRPC, STRUCT/ENDS, IF/ELSE/ENDIF, PROC/ENDP, .LIST, .NOLIST, .TITLE, .PAGE, .ERROR, .WARN" << endl;
            cout << "Pseudo: LD A,(BC)=LDAX B, ...; Z80 block LDI/LDIR/CPI/INI/OUT (16 pseudos)" << endl;
            cout << "Mnemonic synonyms: J→JMP, C→CALL, R→RET" << endl;
            cout << "Preprocessor: #define, #undef, #include, #pragma once, #ifdef, #ifndef, #if, #else, #elif, #endif" << endl;
            cout << "Options:" << endl;
            cout << "  -l <file>    Generate listing file" << endl;
            cout << "  -m <file>    Generate MAP file (symbols and addresses)" << endl;
            cout << "  -L <file>    Export labels for disassembler (address name)" << endl;
            cout << "  -I <dir>     Add directory to #include search path (can be repeated)" << endl;
            cout << "  -f bin|hex|obj   Output format: bin (default), hex (Intel HEX), or obj" << endl;
            cout << "  -cpu 8080|8085  Target CPU (default 8085); 8080 mode warns on 8085-only instructions" << endl;
            cout << "  -W          Enable warnings" << endl;
            cout << "  -Werror     Treat warnings as errors" << endl;
            cout << "  -v           Verbose" << endl;
            cout << "  -h           This help" << endl;
            return 0;
        }
    }

    Assembler assembler;
    assembler.setVerbose(verbose);
    assembler.setOutputFormat(outputFormat);
    assembler.setWarnLevel(warnLevel);
    assembler.setCpuMode(cpuMode);
    assembler.setWerror(werror);

    if (assembler.assemble(inputFile, outputFile, generateListing, includePaths)) {
        if (generateListing && !listingFile.empty()) {
            assembler.generateListingFile(listingFile);
            cout << "Listing generated: " << listingFile << endl;
        }
        if (!mapFile.empty()) {
            assembler.generateMapFile(mapFile);
            cout << "MAP file: " << mapFile << endl;
        }
        if (!labelsFile.empty()) {
            assembler.generateLabelsFile(labelsFile);
            cout << "Labels export: " << labelsFile << endl;
        }
        cout << "Assembly completed successfully!" << endl;
        return 0;
    }

    return 1;
}