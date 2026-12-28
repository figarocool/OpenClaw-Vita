#include <cstring>
#include <memory.h>
#include "StringUtil.h"

using std::string;

// Toglie gli spazi all'inizio
void TrimLeft(std::string &s)
{
    // find first non-space character
    int i = 0;
    int len = (int)s.length();
    while (i <  len)
    {
        char ch = s[i];
        int white =
#ifdef UNICODE
            iswspace(ch);
#else
            isspace(ch);
#endif
        if (!white)
            break;
        ++i;
    }

    if (i<len)
        s = s.substr(i);
}

// Funzione trovata su http://xoomer.virgilio.it/acantato/dev/wildcard/wildmatch.html, che la attribuisce al
// C/C++ Users Journal, scritta da Mike Cornelison. Non e' bella da leggere, ma e' VELOCE: inutile
// riscriverla, anche se usa i goto.

bool WildcardMatch(const char *pat, const char *str) {
    int i, star;

new_segment:

    star = 0;
    if (*pat == '*') {
        star = 1;
        do { pat++; } while (*pat == '*'); /* fine del ciclo */
    } /* fine della condizione */

test_match:

    for (i = 0; pat[i] && (pat[i] != '*'); i++) {
        //if (mapCaseTable[str[i]] != mapCaseTable[pat[i]]) {
        if (str[i] != pat[i]) {
            if (!str[i]) return 0;
            if ((pat[i] == '?') && (str[i] != '.')) continue;
            if (!star) return 0;
            str++;
            goto test_match;
        }
    }
    if (pat[i] == '*') {
        str += i;
        pat += i;
        goto new_segment;
    }
    if (!str[i]) return 1;
    if (i && pat[i - 1] == '*') return 1;
    if (!star) return 0;
    str++;
    goto test_match;
}

string ToStr(int num, int base)
{
    return std::to_string(num);
}

string ToStr(std::string str)
{
    return str;
}

string ToStr(unsigned int num, int base)
{
    return std::to_string(num);
}

string ToStr(unsigned long num, int base)
{
    return std::to_string(num);
}

// Su Windows a 64 bit le dimensioni (size_t) sono di questo tipo
string ToStr(unsigned long long num, int base)
{
    return std::to_string(num);
}

string ToStr(float num)
{
    return std::to_string(num);
}

string ToStr(double num)
{
    return std::to_string(num);
}

string ToStr(bool val)
{
    return (string((val == true ? "true" : "false")));
}

// Da puntatore a testo, vuoto se e' NULL
string ToStr(char* val)
{
    if (val == NULL)
    {
        return "";
    }
    
    return string(val);
}

// Da puntatore a testo, vuoto se e' NULL
string ToStr(const char* val)
{
    if (val == NULL)
    {
        return "";
    }

    return string(val);
}

//---------------------------------------------------------------------------------------------------------------------
// Come split() in Perl: taglia str a ogni separatore
// e mette i pezzi in vec.
//---------------------------------------------------------------------------------------------------------------------
void Split(const string& str, std::vector<std::string>& vec, char delimiter)
{
    vec.clear();
    size_t strLen = str.size();
    if (strLen == 0)
        return;

    size_t startIndex = 0;
    size_t indexOfDel = str.find_first_of(delimiter, startIndex);
    while (indexOfDel != string::npos)
    {
        vec.push_back(str.substr(startIndex, indexOfDel - startIndex));
        startIndex = indexOfDel + 1;
        if (startIndex >= strLen)
            break;
        indexOfDel = str.find_first_of(delimiter, startIndex);
    }
    if (startIndex < strLen)
        vec.push_back(str.substr(startIndex));
}

unsigned long HashName(char const * pIdentStr)
{
    // Trasforma un testo qualunque in un numero di
    // 32 bit. Lo stesso testo da' sempre lo stesso numero,
    // ma due testi diversi potrebbero dare lo stesso.
    //
    // Maiuscole e minuscole valgono uguale, cosi' un errore
    // di battitura non crea problemi.
    //
    // Ispirata al controllo adler32 di Mark Adler,
    // pubblicato con la libreria zlib.

    // il piu' grande numero primo sotto 65536
    unsigned long BASE = 65521L;

    // NMAX e' il piu' grande n per cui 255n(n+1)/2 +
    // (n+1)(BASE-1) <= 2^32-1
    unsigned long NMAX = 5552;

#define DO1(buf,i)  {s1 += tolower(buf[i]); s2 += s1;}
#define DO2(buf,i)  DO1(buf,i); DO1(buf,i+1);
#define DO4(buf,i)  DO2(buf,i); DO2(buf,i+2);
#define DO8(buf,i)  DO4(buf,i); DO4(buf,i+4);
#define DO16(buf)   DO8(buf,0); DO8(buf,8);

    if (pIdentStr == NULL)
        return 0;

    unsigned long s1 = 0;
    unsigned long s2 = 0;

    for (size_t len = strlen(pIdentStr); len > 0;)
    {
        unsigned long k = len < NMAX ? len : NMAX;

        len -= k;

        while (k >= 16)
        {
            DO16(pIdentStr);
            pIdentStr += 16;
            k -= 16;
        }

        if (k != 0) do
        {
            s1 += tolower(*pIdentStr++);
            s2 += s1;
        } while (--k);

        s1 %= BASE;
        s2 %= BASE;
    }

#pragma warning(push)
#pragma warning(disable : 4312)

    return ((s2 << 16) | s1);

#pragma warning(pop)
#undef DO1
#undef DO2
#undef DO4
#undef DO8
#undef DO16
}

std::string GetBaseName(const std::string& path)
{
    return path.substr(path.find_last_of("/\\") + 1);
}

std::string RemoveExtension(const std::string& fileName)
{
    std::string::size_type const p(fileName.find_last_of('.'));
    return fileName.substr(0, p);
}

std::string StripPathAndExtension(const std::string& fullFilePath)
{
    std::string path = GetBaseName(fullFilePath);
    return RemoveExtension(path);
}
