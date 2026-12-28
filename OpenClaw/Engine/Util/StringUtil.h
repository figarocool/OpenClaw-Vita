#ifndef STRINGUTIL_H_
#define STRINGUTIL_H_

#include <vector>
#include <string>

#define MAX_DIGITS_IN_INT 12  // cifre di un int al massimo (-2147483647 sono 11, piu' lo zero finale)

// Toglie gli spazi all'inizio
extern void TrimLeft(std::string &s);

// Conta le righe di un testo
extern int CountLines(const std::wstring &s);

// Confronta un nome con un modello con * e ? - maiuscole e minuscole contano!
extern bool WildcardMatch(const char *pat, const char *str);

extern std::string ToStr(int num, int base = 10);
extern std::string ToStr(unsigned int num, int base = 10);
extern std::string ToStr(unsigned long num, int base = 10);
extern std::string ToStr(unsigned long long num, int base = 10);
extern std::string ToStr(float num);
extern std::string ToStr(double num);
extern std::string ToStr(bool val);
extern std::string ToStr(char* val);
extern std::string ToStr(const char* val);
extern std::string ToStr(std::string str);

// Divide un testo a ogni separatore. Per esempio, con
// std::string test("one,two,three");
// la chiamata
// Split(test, outVec, ',');
// mette in outVec:
// "one", "two", "three"
void Split(const std::string& str, std::vector<std::string>& vec, char delimiter);

unsigned long HashName(char const* identStr);

std::string GetBaseName(const std::string& path);
std::string RemoveExtension(const std::string& fileName);
std::string StripPathAndExtension(const std::string& fullFilePath);

inline bool StringContains(std::string& str, std::string& what)
{
    return str.find(what) != std::string::npos;
}

#endif