

//========================================================================
// MemoryPool.cpp : 
//
// (c) Copyright 2012 Michael L. McShaffry and David Graham
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU Lesser GPL v3
// as published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See 
// http://www.gnu.org/licenses/lgpl-3.0.txt for more details.
//
// You should have received a copy of the GNU Lesser GPL v3
// along with this program; if not, write to the Free Software
// Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
//
//========================================================================

#include "MemoryPool.h"
#include "../StringUtil.h"
#include <stdlib.h>

const static size_t CHUNK_HEADER_SIZE = (sizeof(unsigned char*));

MemoryPool::MemoryPool(void)
{
    Reset();
}

MemoryPool::~MemoryPool(void)
{
    Destroy();
}

bool MemoryPool::Init(unsigned int chunkSize, unsigned int numChunks)
{
    // si puo' chiamare Init() anche senza Destroy()
    if (m_ppRawMemoryArray)
        Destroy();

    // segna grandezza e quantita'
    m_chunkSize = chunkSize;
    m_numChunks = numChunks;

    // prova ad allargare l'elenco
    if (GrowMemoryArray())
        return true;
    return false;
}

void MemoryPool::Destroy(void)
{
    // scrive lo stato della memoria
#ifdef _DEBUG
    std::string str;
    if (m_numAllocs != 0)
        str = "***(" + ToStr(m_numAllocs) + ") ";
    unsigned long totalNumChunks = m_numChunks * m_memArraySize;
    unsigned long wastedMem = (totalNumChunks - m_allocPeak) * m_chunkSize;
    str += "Destroying memory pool: [" + GetDebugName() + ":" + ToStr((unsigned long)m_chunkSize) + "] = " + ToStr(m_allocPeak) + "/" + ToStr((unsigned long)totalNumChunks) + " (" + ToStr(wastedMem) + " bytes wasted)\n";
    ::OutputDebugStringA(str.c_str());  // all'inizio il registro dei messaggi non c'e' ancora, quindi si usa la funzione del sistema
#endif

    // libera tutto
    for (unsigned int i = 0; i < m_memArraySize; ++i)
    {
        free(m_ppRawMemoryArray[i]);
    }
    free(m_ppRawMemoryArray);

    // aggiorna i dati
    Reset();
}

void* MemoryPool::Alloc(void)
{
    // I pezzi sono finiti: ne prende altri. E' un'operazione lenta.
    if (!m_pHead)
    {
        // se non puo' crescere restituisce NULL
        if (!m_toAllowResize)
            return NULL;

        // prova a prenderne altri
        if (!GrowMemoryArray())
            return NULL;  // non c'e' piu' memoria
    }

#ifdef _DEBUG
    // aggiorna i conti
    ++m_numAllocs;
    if (m_numAllocs > m_allocPeak)
        m_allocPeak = m_numAllocs;
#endif

    // prende il primo pezzo e passa al seguente
    unsigned char* pRet = m_pHead;
    m_pHead = GetNext(m_pHead);
    return (pRet + CHUNK_HEADER_SIZE);  // restituisce solo la parte dei dati
}

void MemoryPool::Free(void* pMem)
{
    if (pMem != NULL)      // si puo' chiamare Free() anche con NULL
    {
        // Il puntatore indica solo i dati: da qui si risale al pezzo intero.
        unsigned char* pBlock = ((unsigned char*)pMem) - CHUNK_HEADER_SIZE;

        // rimette il pezzo in testa all'elenco
        SetNext(pBlock, m_pHead);
        m_pHead = pBlock;

#ifdef _DEBUG
        // aggiorna i conti
        --m_numAllocs;
        assert(m_numAllocs >= 0);
#endif
    }
}

// Azzera tutto, senza liberare la memoria
void MemoryPool::Reset(void)
{
    m_ppRawMemoryArray = NULL;
    m_pHead = NULL;
    m_chunkSize = 0;
    m_numChunks = 0;
    m_memArraySize = 0;
    m_toAllowResize = true;
#ifdef _DEBUG
    m_allocPeak = 0;
    m_numAllocs = 0;
#endif
}

bool MemoryPool::GrowMemoryArray(void)
{
#ifdef _DEBUG
    std::string str("Growing memory pool: [" + GetDebugName() + ":" + ToStr((unsigned long)m_chunkSize) + "] = " + ToStr((unsigned long)m_memArraySize + 1) + "\n");
    LOG(str.c_str());  // all'inizio il registro dei messaggi non c'e' ancora, quindi si usa la funzione del sistema
#endif

    // crea un elenco nuovo
    size_t allocationSize = sizeof(unsigned char*) * (m_memArraySize + 1);
    unsigned char** ppNewMemArray = (unsigned char**)malloc(allocationSize);

    // controlla che ci sia riuscito
    if (!ppNewMemArray)
        return false;

    // copia i puntatori che c'erano
    for (unsigned int i = 0; i < m_memArraySize; ++i)
    {
        ppNewMemArray[i] = m_ppRawMemoryArray[i];
    }

    // prende un nuovo blocco di memoria
    ppNewMemArray[m_memArraySize] = AllocateNewMemoryBlock();  // m_memArraySize qui va bene: non e' ancora stato aumentato

    // attacca il blocco in fondo all'elenco
    if (m_pHead)
    {
        unsigned char* pCurr = m_pHead;
        unsigned char* pNext = GetNext(m_pHead);
        while (pNext)
        {
            pCurr = pNext;
            pNext = GetNext(pNext);
        }
        SetNext(pCurr, ppNewMemArray[m_memArraySize]);
    }
    else
    {
        m_pHead = ppNewMemArray[m_memArraySize];
    }

    // distrugge l'elenco vecchio
    if (m_ppRawMemoryArray)
        free(m_ppRawMemoryArray);

    // passa a quello nuovo e aumenta il conto
    m_ppRawMemoryArray = ppNewMemArray;
    ++m_memArraySize;

    return true;
}

unsigned char* MemoryPool::AllocateNewMemoryBlock(void)
{
    // calcola la grandezza di ogni pezzo e di tutto il blocco
    size_t blockSize = m_chunkSize + CHUNK_HEADER_SIZE;  // il pezzo piu' lo spazio per il collegamento
    size_t trueSize = blockSize * m_numChunks;

    // prende la memoria
    unsigned char* pNewMem = (unsigned char*)malloc(trueSize);
    if (!pNewMem)
        return NULL;

    // divide la memoria in pezzi collegati
    unsigned char* pEnd = pNewMem + trueSize;
    unsigned char* pCurr = pNewMem;
    while (pCurr < pEnd)
    {
        // calcola dove comincia il prossimo
        unsigned char* pNext = pCurr + blockSize;

        // collega questo pezzo al prossimo
        unsigned char** ppChunkHeader = (unsigned char**)pCurr;
        ppChunkHeader[0] = (pNext < pEnd ? pNext : NULL);

        // passa al prossimo
        pCurr += blockSize;
    }

    return pNewMem;
}

unsigned char* MemoryPool::GetNext(unsigned char* pBlock)
{
    unsigned char** ppChunkHeader = (unsigned char**)pBlock;
    return ppChunkHeader[0];
}

void MemoryPool::SetNext(unsigned char* pBlockToChange, unsigned char* pNewNext)
{
    unsigned char** ppChunkHeader = (unsigned char**)pBlockToChange;
    ppChunkHeader[0] = pNewNext;
}