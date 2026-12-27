#ifndef __MEMORY_POOL_H__
#define __MEMORY_POOL_H__

//========================================================================
// MemoryPool.h : 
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

//--------------------------------------------------------------------------------------------------
// Memoria presa tutta insieme e divisa in pezzi uguali. Ogni pezzo comincia con 4 byte che
// indicano il prossimo: cosi' i pezzi liberi formano una catena.
//
// A Init() si danno la grandezza dei pezzi, senza quei 4 byte, e quanti prepararne. Per
// cambiarli bisogna distruggere tutto e ricominciare. La memoria usata e' N * (S + 4), piu' pochi
// byte per la classe, con N pezzi grandi S.
//
// Alloc() prende il primo pezzo della catena. Se sono finiti prepara altri N pezzi: di solito e'
// velocissima, ma in quel caso costa, quindi conviene scegliere bene il numero di partenza.
//
// Free() rimette il pezzo in testa alla catena, pronto per essere riusato.
//--------------------------------------------------------------------------------------------------

#include "../../SharedDefines.h"

// Tiene pronti tanti pezzi di memoria uguali, da usare e riusare senza chiederli ogni volta
class MemoryPool
{
    unsigned char** m_ppRawMemoryArray;  // blocchi di memoria, ognuno diviso in pezzi collegati
    unsigned char* m_pHead;  // primo pezzo della catena
    unsigned int m_chunkSize, m_numChunks;  // grandezza di ogni pezzo e quanti ce ne sono in un blocco
    unsigned int m_memArraySize;  // quanti blocchi ci sono
    bool m_toAllowResize;  // vero se quando si riempie puo' crescere

    // conti che servono solo per le prove
#ifdef _DEBUG
    std::string m_debugName;
    unsigned long m_allocPeak, m_numAllocs;
#endif

public:
    // creazione
    MemoryPool(void);
    ~MemoryPool(void);
    bool Init(unsigned int chunkSize, unsigned int numChunks);
    void Destroy(void);

    // prendere e lasciare memoria
    void* Alloc(void);
    void Free(void* pMem);
    unsigned int GetChunkSize(void) const { return m_chunkSize; }

    // impostazioni
    void SetAllowResize(bool toAllowResize) { m_toAllowResize = toAllowResize; }

    // funzioni per le prove
#ifdef _DEBUG
    void SetDebugName(const char* debugName) { m_debugName = debugName; }
    std::string GetDebugName(void) const { return m_debugName; }
#else
    void SetDebugName(const char* debugName) { }
    //std::string GetDebugName(void) const { return (std::string("<No Name>")); }
    const char* GetDebugName(void) const { return "<No Name>"; }
#endif

private:
    // azzera i dati interni
    void Reset(void);

    // aiuti per prendere la memoria
    bool GrowMemoryArray(void);
    unsigned char* AllocateNewMemoryBlock(void);

    // gestione della catena
    unsigned char* GetNext(unsigned char* pBlock);
    void SetNext(unsigned char* pBlockToChange, unsigned char* pNewNext);

    // non si puo' copiare
    MemoryPool(const MemoryPool& memPool) {}
};

#endif //__MEMORY_POOL_H__