#ifndef __ZIPFILE_H__
#define __ZIPFILE_H__
//========================================================================
// ZipFile.h : lettura dei file ZIP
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

#include "../SharedDefines.h"

typedef std::map<std::string, int> ZipContentsMap;        // dal percorso al numero del file
typedef std::vector<std::string> FileList;
typedef std::map<std::string, FileList> DirToFileListMap;

// Legge un archivio ZIP
class ZipFile
{
public:
    ZipFile() { m_nEntries = 0; m_pFile = NULL; m_pDirData = NULL; m_pFileBuffer = NULL; }
    virtual ~ZipFile() { End(); fclose(m_pFile); delete[] m_pFileBuffer; }

    bool Init(const std::string &resFileName);
    void End();

    int GetNumFiles()const { return m_nEntries; }
    std::string GetFilename(int i) const;
    int GetFileLen(int i) const;
    bool ReadFile(int i, void *pBuf);
    std::vector<std::string> GetAllFilesInDirectory(const std::string& dirPath);

    // Per scompattare da un altro thread
    bool ReadLargeFile(int i, void *pBuf, void(*progressCallback)(int, bool &));

    int Find(const std::string &path) const;

    ZipContentsMap m_ZipContentsMap;
    DirToFileListMap m_DirToFileListMap;

private:
    struct TZipDirHeader;
    struct TZipDirFileHeader;
    struct TZipLocalHeader;

    FILE *m_pFile;        // File ZIP
    char *m_pDirData;    // Dati grezzi.
    char *m_pFileBuffer;  // Lettura da un file in memoria
    std::vector<char> m_FileBytes;   // Tutto l'archivio, se e' piccolo

    bool ReadBytes(size_t offset, void* pDest, size_t size);
    int  m_nEntries;    // Quanti file ci sono.

    // Dove comincia ogni voce dentro pDirData.
    const TZipDirFileHeader **m_papDir;
};

#endif