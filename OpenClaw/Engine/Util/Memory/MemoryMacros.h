#ifndef __MEMORY_MACROS_H__
#define __MEMORY_MACROS_H__
//========================================================================
// MemoryMacros.h : 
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

//---------------------------------------------------------------------------------------------------------------------
// Queste macro fanno usare facilmente a una classe la memoria preparata in anticipo:
// 1) MEMORYPOOL_DECLARATION() nella dichiarazione della classe
// 2) MEMORYPOOL_DEFINITION() nel file cpp
// 3) MEMORYPOOL_AUTOINIT() o MEMORYPOOL_AUTOINIT_DEBUGNAME() nel file cpp
//
// Da quel momento gli oggetti della classe prendono la memoria da li'.
//---------------------------------------------------------------------------------------------------------------------


//---------------------------------------------------------------------------------------------------------------------
// Va dentro la classe che deve usare la memoria preparata. Dichiara gli operatori new e delete
// e l'oggetto MemoryPool.
//
// IMPORTANTE: InitMemoryPool() e DestroyMemoryPool() vanno chiamate a mano, a meno di usare
// la macro GCC_MEMORYPOOL_AUTOINIT() piu' sotto.
//---------------------------------------------------------------------------------------------------------------------
#define MEMORYPOOL_DECLARATION(__defaultNumChunks__) \
    public: \
        static MemoryPool* s_pMemoryPool; \
        static void InitMemoryPool(unsigned int numChunks = __defaultNumChunks__, const char* debugName = 0); \
        static void DestroyMemoryPool(void); \
        static void* operator new(size_t size); \
        static void operator delete(void* pPtr); \
        static void* operator new[](size_t size); \
        static void operator delete[](void* pPtr); \
    private: \


//---------------------------------------------------------------------------------------------------------------------
// Scrive gli operatori new e delete della classe, che prendono la memoria da MemoryPool.
// Va nel file cpp dove stanno le funzioni della classe.
//    - _className_:        nome della classe.
//---------------------------------------------------------------------------------------------------------------------
#define MEMORYPOOL_DEFINITION(_className_) \
    MemoryPool* _className_::s_pMemoryPool = NULL;\
    void _className_::InitMemoryPool(unsigned int numChunks, const char* debugName) \
        { \
        if (s_pMemoryPool != NULL) \
                { \
            LOG_ERROR("s_pMemoryPool is not NULL.  All data will be destroyed.  (Ignorable)"); \
            SAFE_DELETE(s_pMemoryPool); \
                } \
        s_pMemoryPool = new MemoryPool; \
        if (debugName) \
            s_pMemoryPool->SetDebugName(debugName); \
                else \
            s_pMemoryPool->SetDebugName(#_className_); \
        s_pMemoryPool->Init(sizeof(_className_), numChunks); \
        } \
    void _className_::DestroyMemoryPool(void) \
        { \
        assert(s_pMemoryPool != NULL); \
        SAFE_DELETE(s_pMemoryPool); \
        } \
    void* _className_::operator new(size_t size) \
        { \
        assert(s_pMemoryPool); \
        void* pMem = s_pMemoryPool->Alloc(); \
        return pMem; \
        } \
    void _className_::operator delete(void* pPtr) \
        { \
        assert(s_pMemoryPool); \
        s_pMemoryPool->Free(pPtr); \
        } \
    void* _className_::operator new[](size_t size) \
        { \
        assert(s_pMemoryPool); \
        void* pMem = s_pMemoryPool->Alloc(); \
        return pMem; \
        } \
    void _className_::operator delete[](void* pPtr) \
        { \
        assert(s_pMemoryPool); \
        s_pMemoryPool->Free(pPtr); \
        } \


//---------------------------------------------------------------------------------------------------------------------
// Crea un oggetto che prepara la memoria all'avvio del programma e la libera alla fine,
// cosi' non bisogna farlo a mano.
//---------------------------------------------------------------------------------------------------------------------
#define MEMORYPOOL_AUTOINIT_DEBUGNAME(_className_, _numChunks_, _debugName_) \
class _className_ ## _AutoInitializedMemoryPool \
{ \
public: \
    _className_ ## _AutoInitializedMemoryPool(void); \
    ~_className_ ## _AutoInitializedMemoryPool(void); \
}; \
_className_ ## _AutoInitializedMemoryPool::_className_ ## _AutoInitializedMemoryPool(void) \
{ \
    _className_::InitMemoryPool(_numChunks_, _debugName_); \
} \
_className_ ## _AutoInitializedMemoryPool::~_className_ ## _AutoInitializedMemoryPool(void) \
{ \
    _className_::DestroyMemoryPool(); \
} \
static _className_ ## _AutoInitializedMemoryPool s_ ## _className_ ## _AutoInitializedMemoryPool; \

#define MEMORYPOOL_AUTOINIT(_className_, _numChunks_) MEMORYPOOL_AUTOINIT_DEBUGNAME(_className_, _numChunks_, #_className_)

#endif