//========================================================================
// ZipFile.cpp : lettura dei file ZIP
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

#define _CRT_SECURE_NO_DEPRECATE

#include <cctype>            // for std::tolower
#include <memory>

#include "ZipFile.h"

#include "Miniz.h"
#include <string.h>

// Serve per Windows...
#ifndef _MAX_PATH
#define _MAX_PATH 260
#endif

// --------------------------------------------------------------------------
// Strutture del formato ZIP: devono restare compatte, senza spazi in mezzo.
// --------------------------------------------------------------------------

#pragma pack(1)
// --------------------------------------------------------------------------
// ZipFile::TZipLocalHeader - intestazione di ogni file
// --------------------------------------------------------------------------
struct ZipFile::TZipLocalHeader
{
    enum
    {
        SIGNATURE = 0x04034b50,
    };
    uint32   sig;
    uint16   version;
    uint16   flag;
    uint16   compression;      // Z_NO_COMPRESSION oppure Z_DEFLATED
    uint16   modTime;
    uint16   modDate;
    uint32   crc32;
    uint32   cSize;
    uint32   ucSize;
    uint16   fnameLen;         // Dopo l'intestazione c'e' il nome del file.
    uint16   xtraLen;          // Dopo il nome c'e' il campo aggiuntivo.
};

// --------------------------------------------------------------------------
// ZipFile::TZipDirHeader - intestazione dell'indice
// --------------------------------------------------------------------------
struct ZipFile::TZipDirHeader
{
    enum
    {
        SIGNATURE = 0x06054b50
    };
    uint32   sig;
    uint16   nDisk;
    uint16   nStartDisk;
    uint16   nDirEntries;
    uint16   totalDirEntries;
    uint32   dirSize;
    uint32   dirOffset;
    uint16   cmntLen;
};

// --------------------------------------------------------------------------
// ZipFile::TZipDirFileHeader - una voce dell'indice
// --------------------------------------------------------------------------
struct ZipFile::TZipDirFileHeader
{
    enum
    {
        SIGNATURE = 0x02014b50
    };
    uint32   sig;
    uint16   verMade;
    uint16   verNeeded;
    uint16   flag;
    uint16   compression;      // COMP_xxxx
    uint16   modTime;
    uint16   modDate;
    uint32   crc32;
    uint32   cSize;            // Grandezza compressa
    uint32   ucSize;           // Grandezza originale
    uint16   fnameLen;         // Dopo l'intestazione c'e' il nome del file.
    uint16   xtraLen;          // Dopo il nome c'e' il campo aggiuntivo.
    uint16   cmntLen;          // Dopo il campo aggiuntivo c'e' il commento.
    uint16   diskStart;
    uint16   intAttr;
    uint32   extAttr;
    uint32   hdrOffset;

    char *GetName() const { return (char *)(this + 1); }
    char *GetExtra() const { return GetName() + fnameLen; }
    char *GetComment() const { return GetExtra() + xtraLen; }
};

#pragma pack()

static bool IsZipDir(const std::string& node)
{
    return node.back() == '/';
}

// Mette le lettere minuscole
static char* string_to_lowercase(char* s)
{
    char* tmp = s;

    for (; *tmp; ++tmp) {
        *tmp = tolower((unsigned char)*tmp);
    }

    return s;
}

// --------------------------------------------------------------------------
// Init
// Apre l'archivio e legge l'indice.
// Vuole un FILE* aperto in lettura.
// --------------------------------------------------------------------------
bool ZipFile::Init(const std::string &resFileName)
{
    End();

    m_pFile = fopen(resFileName.c_str(), "rb");
    if (!m_pFile)
        return false;

    m_pFileBuffer = new char[128 * 1024];
    setvbuf(m_pFile, m_pFileBuffer, _IOFBF, 128 * 1024);

    // Se in fondo non ci sono commenti, legge tutta la parte finale.
    TZipDirHeader dh;

    fseek(m_pFile, -(int)sizeof(dh), SEEK_END);
    long dhOffset = ftell(m_pFile);
    memset(&dh, 0, sizeof(dh));
    if (fread(&dh, sizeof(dh), 1, m_pFile) != 1)
        return false;

    // Controllo
    if (dh.sig != TZipDirHeader::SIGNATURE)
        return false;

    // L'archivio del gioco e' mezzo mega: tenendolo in memoria non si torna sulla scheda per ogni file
    m_FileBytes.clear();
    const long fileSize = dhOffset + (long)sizeof(dh);
    if (fileSize <= 8 * 1024 * 1024)
    {
        m_FileBytes.resize(fileSize);
        fseek(m_pFile, 0, SEEK_SET);
        if (fread(m_FileBytes.data(), fileSize, 1, m_pFile) != 1)
            return false;
    }

    // Va all'inizio dell'indice.
    fseek(m_pFile, dhOffset - dh.dirSize, SEEK_SET);

    // Prende la memoria e lo legge tutto.
    m_pDirData = new /*(std::nothrow)*/ char[dh.dirSize + dh.nDirEntries*sizeof(*m_papDir)];
    if (!m_pDirData)
        return false;
    memset(m_pDirData, 0, dh.dirSize + dh.nDirEntries*sizeof(*m_papDir));
    if (fread(m_pDirData, dh.dirSize, 1, m_pFile) != 1)
        return false;

    // Ora guarda ogni voce.
    char *pfh = m_pDirData;
    m_papDir = (const TZipDirFileHeader **)(m_pDirData + dh.dirSize);

    bool success = true;

    //std::string lastDirPath = "/";
    std::string dirPath;

    for (int i = 0; i < dh.nDirEntries && success; i++)
    {
        TZipDirFileHeader &fh = *(TZipDirFileHeader*)pfh;

        // Segna dove sta ogni voce, per trovarla subito.
        m_papDir[i] = &fh;

        // Controlla che la voce sia valida.
        if (fh.sig != TZipDirFileHeader::SIGNATURE)
            success = false;
        else
        {
            pfh += sizeof(fh);

            for (int charIdx = 0; charIdx < fh.fnameLen; ++charIdx)
            {
                if (pfh[charIdx] == '\\')
                {
                    pfh[charIdx] = '/';
                }
            }

            char fileName[_MAX_PATH];
            memcpy(fileName, pfh, fh.fnameLen);
            fileName[fh.fnameLen] = 0;
            string_to_lowercase(fileName);
            std::string spath = fileName;
            spath.insert(0, "/");
            m_ZipContentsMap[spath] = i;

            //LOG("spath: " + spath);

            // Salta nome, campo aggiuntivo e commento.
            pfh += fh.fnameLen + fh.xtraLen + fh.cmntLen;

            std::string dirName = spath;
            auto pos = dirName.rfind("/");
            if (pos != std::string::npos)
            {
                if (pos == 0) {
                    dirName = "/";
                } else {
                    dirName.erase(pos);
                }
            }
            if (dirName.back() != '/')
            {
                dirName += '/';
            }
            //LOG("DirName: " + dirName);

            if (!IsZipDir(spath))
            {
                m_DirToFileListMap[dirName].push_back(spath);
            }
        }
    }
    if (!success)
    {
        SAFE_DELETE_ARRAY(m_pDirData);
    }
    else
    {
        m_nEntries = dh.nDirEntries;
    }

    /*for (auto it : m_DirToFileListMap)
    {
        LOG("DIR: " + it.first);
        LOG("--------------");
        for (auto it2 : it.second)
        {
            LOG("FILE: " + it2);
        }
        LOG("==============");
    }*/

    return success;
}

int ZipFile::Find(const std::string &path) const
{
    std::string lowerCase = path;
    std::transform(lowerCase.begin(), lowerCase.end(), lowerCase.begin(), (int(*)(int)) std::tolower);
    // Se il nome non comincia con la barra, per esempio "folder1/folder2/file1",
    // lo si porta alla forma "/folder1/folder2/file1"
    if (lowerCase.size() > 0 && lowerCase[0] != '/')
    {
        lowerCase.insert(0, "/");
    }
    ZipContentsMap::const_iterator i = m_ZipContentsMap.find(lowerCase);
    if (i == m_ZipContentsMap.end())
        return -1;

    return i->second;
}

std::vector<std::string>  ZipFile::GetAllFilesInDirectory(const std::string& dirPath)
{
    return {};
}

// --------------------------------------------------------------------------
// End
// Chiude l'archivio
// --------------------------------------------------------------------------
void ZipFile::End()
{
    m_ZipContentsMap.clear();
    SAFE_DELETE_ARRAY(m_pDirData);
    m_nEntries = 0;
}

// --------------------------------------------------------------------------
// GetFilename
// Nome di un file
// Vuole il numero del file e lo spazio in cui scrivere il nome
// --------------------------------------------------------------------------
std::string ZipFile::GetFilename(int i)  const
{
    std::string fileName = "";
    if (i >= 0 && i < m_nEntries)
    {
        char pszDest[_MAX_PATH];
        memcpy(pszDest, m_papDir[i]->GetName(), m_papDir[i]->fnameLen);
        pszDest[m_papDir[i]->fnameLen] = '\0';
        fileName = pszDest;

        if (fileName.size() > 0 && fileName[0] != '/')
        {
            fileName.insert(0, "/");
        }
    }
    return fileName;
}


// --------------------------------------------------------------------------
// GetFileLen
// Lunghezza di un file, per sapere quanta memoria serve
// Vuole il numero del file.
// --------------------------------------------------------------------------
int ZipFile::GetFileLen(int i) const
{
    if (i < 0 || i >= m_nEntries)
        return -1;
    else
        return m_papDir[i]->ucSize;
}

// --------------------------------------------------------------------------
// ReadFile
// Scompatta un file intero
// Vuole il numero del file e la memoria gia' pronta
// --------------------------------------------------------------------------
bool ZipFile::ReadBytes(size_t offset, void* pDest, size_t size)
{
    if (!m_FileBytes.empty())
    {
        if (offset > m_FileBytes.size() || size > m_FileBytes.size() - offset)
            return false;
        memcpy(pDest, m_FileBytes.data() + offset, size);
        return true;
    }
    return fseek(m_pFile, (long)offset, SEEK_SET) == 0 && fread(pDest, 1, size, m_pFile) == size;
}

bool ZipFile::ReadFile(int i, void *pBuf)
{
    if (pBuf == NULL || i < 0 || i >= m_nEntries)
        return false;

    // Legge tutto il file in una volta:
    // non va bene per file enormi

    // Va al file e legge la sua intestazione.
    TZipLocalHeader h;

    memset(&h, 0, sizeof(h));
    if (!ReadBytes(m_papDir[i]->hdrOffset, &h, sizeof(h)))
        return false;
    if (h.sig != TZipLocalHeader::SIGNATURE)
        return false;

    // Salta i campi aggiuntivi
    const size_t dataOffset = m_papDir[i]->hdrOffset + sizeof(h) + h.fnameLen + h.xtraLen;

    if (h.compression == Z_NO_COMPRESSION)
    {
        // Non e' compresso: si legge e basta.
        if (!ReadBytes(dataOffset, pBuf, h.cSize))
            return false;
        return true;
    }
    else if (h.compression != Z_DEFLATED)
        return false;

    // Prende la memoria e legge tutti i dati compressi
    std::unique_ptr<char[]> pcData = std::unique_ptr<char[]>{ new /*(std::nothrow)*/ char[h.cSize] };
    if (!pcData)
        return false;

    memset(pcData.get(), 0, h.cSize);
    if (!ReadBytes(dataOffset, pcData.get(), h.cSize))
        return false;

    bool ret = true;

    // Prepara la decompressione.
    z_stream stream;
    int err;

    stream.next_in = (Bytef*)pcData.get();
    stream.avail_in = (uInt)h.cSize;
    stream.next_out = (Bytef*)pBuf;
    stream.avail_out = h.ucSize;
    stream.zalloc = (alloc_func)0;
    stream.zfree = (free_func)0;

    // Decomprime. wbits < 0 vuol dire che i dati non hanno l'intestazione di zlib.
    err = inflateInit2(&stream, -MAX_WBITS);
    if (err == Z_OK)
    {
        err = inflate(&stream, Z_FINISH);
        inflateEnd(&stream);
        if (err == Z_STREAM_END)
            err = Z_OK;
        inflateEnd(&stream);
    }
    if (err != Z_OK)
        ret = false;

    return ret;
}



// --------------------------------------------------------------------------
// ReadLargeFile
// Scompatta un file a pezzi, avvisando a che punto e'.
// Vuole il numero del file e la memoria gia' pronta
// --------------------------------------------------------------------------
bool ZipFile::ReadLargeFile(int i, void *pBuf, void(*progressCallback)(int, bool &))
{
    if (pBuf == NULL || i < 0 || i >= m_nEntries)
        return false;

    // Legge tutto il file in una volta:
    // non va bene per file enormi

    // Va al file e legge la sua intestazione.
    fseek(m_pFile, m_papDir[i]->hdrOffset, SEEK_SET);
    TZipLocalHeader h;

    memset(&h, 0, sizeof(h));
    if (fread(&h, sizeof(h), 1, m_pFile) != 1)
        return false;
    if (h.sig != TZipLocalHeader::SIGNATURE)
        return false;

    // Salta i campi aggiuntivi
    fseek(m_pFile, h.fnameLen + h.xtraLen, SEEK_CUR);

    if (h.compression == Z_NO_COMPRESSION)
    {
        // Non e' compresso: si legge e basta.
        if (fread(pBuf, h.cSize, 1, m_pFile) != 1)
            return false;
        return true;
    }
    else if (h.compression != Z_DEFLATED)
        return false;

    // Prende la memoria e legge tutti i dati compressi
    std::unique_ptr<char[]> pcData = std::unique_ptr<char[]>{ new /*(std::nothrow)*/ char[h.cSize] };
    if (!pcData)
        return false;

    memset(pcData.get(), 0, h.cSize);
    if (fread(pcData.get(), h.cSize, 1, m_pFile) != 1)
        return false;

    bool ret = true;

    // Prepara la decompressione.
    z_stream stream;
    int err;

    stream.next_in = (Bytef*)pcData.get();
    stream.avail_in = (uInt)h.cSize;
    stream.next_out = (Bytef*)pBuf;
    stream.avail_out = (128 * 1024); //  read 128k at a time h.ucSize;
    stream.zalloc = (alloc_func)0;
    stream.zfree = (free_func)0;

    // Decomprime. wbits < 0 vuol dire che i dati non hanno l'intestazione di zlib.
    err = inflateInit2(&stream, -MAX_WBITS);
    if (err == Z_OK)
    {
        uInt count = 0;
        bool cancel = false;
        while (stream.total_in < (uInt)h.cSize && !cancel)
        {
            err = inflate(&stream, Z_SYNC_FLUSH);
            if (err == Z_STREAM_END)
            {
                err = Z_OK;
                break;
            }
            else if (err != Z_OK)
            {
                assert(false && "Something happened.");
                break;
            }

            stream.avail_out = (128 * 1024);
            stream.next_out += stream.total_out;

            progressCallback(count * 100 / h.cSize, cancel);
        }
        inflateEnd(&stream);
    }
    if (err != Z_OK)
        ret = false;

    return ret;
}
