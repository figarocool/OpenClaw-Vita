
//  EnumString - da valori enum a testo e ritorno
//  Author: Francis Xavier Joseph Pulikotil
//
//  This code is free software: you can do whatever you want with it,
//	although I would appreciate if you gave credit where it's due.
//
//  This code is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.

#ifndef ENUMSTRING_HEADER
#define ENUMSTRING_HEADER

/* Esempio

L'elenco WeekEnd
enum WeekEnd
{
Sunday = 1,
Saturday = 7
};

I testi di WeekEnd
Begin_Enum_String( WeekEnd )
{
Enum_String( Sunday );
Enum_String( Saturday );
}
End_Enum_String;

Da WeekEnd a testo
const std::string &str = EnumString<WeekEnd>::From( Saturday );
ora str e' "Saturday"

Da testo a WeekEnd
WeekEnd w;
EnumString<WeekEnd>::To( w, "Sunday" );
ora w e' Sunday
*/

#include <string>
#include <map>
#include <cassert>

// Macro di aiuto

#define Begin_Enum_String(EnumerationName)                                      \
    template <> struct EnumString<EnumerationName> :                            \
    public EnumStringBase< EnumString<EnumerationName>, EnumerationName >   \
    {                                                                           \
    static void RegisterEnumerators()
//      {

#define Enum_String(EnumeratorName)                                             \
    RegisterEnumerator(EnumeratorName, #EnumeratorName);
//      }

#define End_Enum_String                                                         \
    }

// Classe base di EnumString
template <class DerivedType, class EnumType>
class EnumStringBase
{
    // Tipi
protected:
    typedef std::map<std::string, EnumType> AssocMap;

protected:
    // Costruttore e distruttore
    explicit EnumStringBase();
    ~EnumStringBase();

private:
    // Copia e assegnazione
    EnumStringBase(const EnumStringBase &);
    const EnumStringBase &operator =(const EnumStringBase &);

    // Funzioni
private:
    static AssocMap &GetMap();

protected:
    // Registra un valore
    // e il suo testo.
    static void RegisterEnumerator(const EnumType e, const std::string &eStr);

public:
    // Da valore a testo.
    // Testo vuoto se il valore non e' registrato.
    static const std::string &From(const EnumType e);

    // Da testo a valore.
    // Vero se ci riesce, falso altrimenti.
    static const bool To(EnumType &e, const std::string &str);
};

// EnumString
// Ogni elenco ha la sua versione di questa classe,
//       con la propria RegisterEnumerators().
template <class EnumType>
struct EnumString : public EnumStringBase< EnumString<EnumType>, EnumType >
{
    static void RegisterEnumerators();
};

// Funzioni

template <class D, class E>
typename EnumStringBase<D, E>::AssocMap &EnumStringBase<D, E>::GetMap()
{
    // Dal testo al valore
    static AssocMap assocMap;
    static bool     bFirstAccess = true;

    // La prima volta l'elenco va riempito.
    if (bFirstAccess)
    {
        bFirstAccess = false;
        D::RegisterEnumerators();
        assert(!assocMap.empty());
    }

    return assocMap;
}

template <class D, class E>
void EnumStringBase<D, E>::RegisterEnumerator(const E e, const std::string &eStr)
{
    const bool bRegistered = GetMap().insert(typename AssocMap::value_type(eStr, e)).second;
    assert(bRegistered);
    (void)sizeof(bRegistered); // Evita l'avviso di variabile non usata nella versione finale.
}

template <class D, class E>
const std::string &EnumStringBase<D, E>::From(const E e)
{
    for (;;) // Blocco di codice
    {
        // Cerca il valore nell'elenco
        typename AssocMap::const_iterator i;
        for (i = GetMap().begin(); i != GetMap().end(); ++i)
        if ((*i).second == e)
            break;

        // Se non c'e' non si puo' convertire
        if (i == GetMap().end())
            break;

        // Guarda se ce n'e' un altro con lo stesso valore
        typename AssocMap::const_iterator j(i);
        for (++j; j != GetMap().end(); ++j)
        if ((*j).second == e)
            break;

        // Se ce n'e' un altro uguale non si sa quale scegliere
        if (j != GetMap().end())
            break;

        // Un solo testo corrisponde al valore
        return (*i).first;
    }

    // Non si puo' convertire: testo vuoto.
    static const std::string dummy;
    return dummy;
}

template <class D, class E>
const bool EnumStringBase<D, E>::To(E &e, const std::string &str)
{
    // Cerca il testo nell'elenco.
    const typename AssocMap::const_iterator itr(GetMap().find(str));

    // Se c'e' restituisce il suo valore.
    if (itr != GetMap().end())
    {
        e = (*itr).second;
        return true;
    }

    // Non c'e': non si puo' convertire.
    return false;
}

#endif