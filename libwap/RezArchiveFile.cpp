#include <vector>
#include <cstdio>
#include <algorithm>
#include <string.h>
#include <stdint.h>
#include <mutex>
#include <map>
#include <string>
#include <string.h>
#include <cctype>

#include "libwap.h"
#include <list>

using namespace std;

/*************************************************************************/
/**************************** PRIVATE STRUCTURES *************************/
/*************************************************************************/

// Le ultime parti lette dell'archivio. I file di un livello stanno quasi tutti vicini: leggendone
// un pezzo grande per volta bastano poche letture, e sulla scheda della Vita ognuna costa 20 millesimi
class RezBlocks
{
public:
    bool Read(FILE* file, uint32_t offset, char* dest, uint32_t size)
    {
        while (size > 0)
        {
            const Block* block = Find(file, offset / BLOCK_SIZE);
            const uint32_t start = offset % BLOCK_SIZE;
            if (block == NULL || start >= block->data.size())
            {
                return false;
            }
            const uint32_t count = std::min(size, (uint32_t)block->data.size() - start);
            memcpy(dest, &block->data[start], count);
            offset += count;
            dest += count;
            size -= count;
        }
        return true;
    }

private:
    static const uint32_t BLOCK_SIZE = 256 * 1024;
    static const size_t MAX_BLOCKS = 16;

    struct Block
    {
        uint32_t number;
        std::vector<char> data;
    };

    // Il blocco usato per ultimo sta in cima; quando sono troppi si riusa quello in fondo
    const Block* Find(FILE* file, uint32_t number)
    {
        for (auto it = m_blocks.begin(); it != m_blocks.end(); ++it)
        {
            if (it->number == number)
            {
                m_blocks.splice(m_blocks.begin(), m_blocks, it);
                return &m_blocks.front();
            }
        }
        if (m_blocks.size() < MAX_BLOCKS)
        {
            m_blocks.emplace_front();
        }
        else
        {
            m_blocks.splice(m_blocks.begin(), m_blocks, std::prev(m_blocks.end()));
        }
        Block& block = m_blocks.front();
        block.number = number;
        block.data.resize(BLOCK_SIZE);
        const bool found = fseek(file, (long)number * BLOCK_SIZE, SEEK_SET) == 0;
        const size_t count = found ? fread(block.data.data(), 1, BLOCK_SIZE, file) : 0;
        if (count == 0)
        {
            m_blocks.pop_front();
            return NULL;
        }
        // L'ultimo blocco dell'archivio e' piu' corto
        block.data.resize(count);
        return &block;
    }

    std::list<Block> m_blocks;
};

struct RezArchiveFileEntry
{
    RezArchive* rezArchive;
    FILE* file;
    std::mutex mutex;
    RezBlocks blocks;
};

// L'indice dell'archivio (cartelle e nomi dei file), letto tutto insieme.
// Sulla Vita ogni spostamento nel file costa caro: leggendolo un numero alla volta il gioco non partiva.
struct RezIndex
{
    std::vector<char> bytes;
    uint32_t start;         // da che punto del file comincia

    template <typename T>
    void Read(T* dest, uint32_t offset) const
    {
        memset(dest, 0, sizeof(*dest));
        if (offset >= start && (uint64_t)offset - start + sizeof(*dest) <= bytes.size())
        {
            memcpy(dest, &bytes[offset - start], sizeof(*dest));
        }
    }

    // Una scritta che finisce con uno zero
    std::string ReadName(uint32_t offset) const
    {
        std::string name;
        for (char c; Read(&c, offset), c != 0; offset++)
        {
            name += c;
        }
        return name;
    }
};

/*************************************************************************/
/******************** PRIVATE DATA GLOBAL VARIABLES **********************/
/*************************************************************************/

typedef std::vector<RezFile*> RezFileVec;

static std::map<RezArchive*, RezArchiveFileEntry*> g_rezArchiveFileEntryMap;
static std::map<RezFile*, char*> g_rezFileDataMap;
static std::map<RezArchive*, RezFileVec*> g_rezArchiveFilesMap;

uint8_t directorySeparator = '/';

/*************************************************************************/
/*************************** HELPER FUNCTIONS ****************************/
/*************************************************************************/

static bool ReadBytes(FILE* file, uint32_t offset, void* dest, size_t size)
{
    return fseek(file, offset, SEEK_SET) == 0 && fread(dest, 1, size, file) == size;
}

static char* StdStringToCharArray(std::string source)
{
    char* ret = new char[source.length() + 1];
    strcpy(ret, source.c_str());
    return ret;
}

static std::vector<std::string> SplitStringIntoTokens(const char* input, char delim)
{
    uint32_t i;
    uint32_t inputLength = strlen(input);
    std::string token;
    std::vector<std::string> tokensVector;

    // Validity check
    if ((input == NULL) || (inputLength == 0))
    {
        // Return empty vector
        return tokensVector;
    }

    for (i = 0; i < inputLength; i++)
    {
        if (input[i] == delim)
        {
            if (token.empty())
            {
                continue;
            }

            tokensVector.push_back(token);
            token.clear();
            continue;
        }
        token += input[i];
    }

    // Add leftover token if there is any
    if (token.length() > 0)
    {
        tokensVector.push_back(token);
    }

    return tokensVector;
}

void ToLower(char* string)
{
    if (string == NULL)
    {
        return;
    }

    size_t len = strlen(string);
    std::transform(string, string + len, string, (int(*)(int)) std::tolower);
}

/*************************************************************************/
/************************** API IMPLEMENTATIONS **************************/
/*************************************************************************/

char* WAP_GetRezFileData(RezFile* rezFile)
{
    // Check if we got valid input
    if ((rezFile == NULL) || (rezFile->owner == NULL))
    {
        return NULL;
    }

    // Check if we already accessed this file
    if (g_rezFileDataMap.count(rezFile) != 0)
    {
        return g_rezFileDataMap[rezFile];
    }
    else
    {
        // First time accessing it, we have to allocate it and load it

        // Check if there is REZ archive entry
        if (g_rezArchiveFileEntryMap.count(rezFile->owner) == 0)
        {
            return NULL;
        }

        RezArchiveFileEntry* rezArchiveFileEntry = g_rezArchiveFileEntryMap[rezFile->owner];

        std::lock_guard<std::mutex> lock(rezArchiveFileEntry->mutex);

        // Seek to file's offset within REZ file and load it
        char* data = new char[rezFile->size];
        if (!rezArchiveFileEntry->blocks.Read(rezArchiveFileEntry->file, rezFile->offset, data, rezFile->size))
        {
            delete[] data;
            return NULL;
        }
        g_rezFileDataMap[rezFile] = data;
    }

    return g_rezFileDataMap[rezFile];
}

void WAP_FreeFileData(RezFile* rezFile)
{
    // Check validity
    if (rezFile == NULL)
    {
        return;
    }

    // Check if file data for this REZ file are loaded
    if (g_rezFileDataMap.count(rezFile) == 0)
    {
        // Nothing to do
        return;
    }

    delete[] g_rezFileDataMap[rezFile];
    g_rezFileDataMap[rezFile] = NULL;
    g_rezFileDataMap.erase(rezFile);
}

static RezFile* GetChildFile(RezDirectory* rezFileDirectory, std::string fileName)
{
    uint32_t i;
    RezFile* searchedFile = NULL;

    // Check validity
    if ((rezFileDirectory == NULL) || (rezFileDirectory->directoryContents == NULL) ||
        (fileName.length() == 0))
    {
        return NULL;
    }

    for (i = 0; i < rezFileDirectory->directoryContents->rezFilesCount; i++)
    {
        std::string rezFileName(rezFileDirectory->directoryContents->rezFiles[i]->name);
        rezFileName.append(".").append(rezFileDirectory->directoryContents->rezFiles[i]->extension);
        if (fileName.compare(rezFileName) == 0)
        {
            searchedFile = rezFileDirectory->directoryContents->rezFiles[i];
            break;
        }
    }

    return searchedFile;
}

static RezDirectory* GetChildDirectory(RezDirectory* currentDirectory, std::string& searchedDirectoryName)
{
    uint32_t i;
    RezDirectory* searchedDirectory = NULL;

    // Check validity
    if (currentDirectory == NULL)
    {
        return NULL;
    }

    for (i = 0; i < currentDirectory->directoryContents->rezDirectoriesCount; i++)
    {
        if (strcmp(currentDirectory->directoryContents->rezDirectories[i]->name, searchedDirectoryName.c_str()) == 0)
        {
            searchedDirectory = currentDirectory->directoryContents->rezDirectories[i];
            break;
        }
    }

    return searchedDirectory;
}

RezDirectory* WAP_GetRezDirectoryFromRezArchive(RezArchive* rezArchive, const char* rezDirectoryPath)
{
    // Check if we got valid input
    if (rezArchive == NULL)
    {
        return NULL;
    }

    // If given path to searched directory is NULL or empty, return root directory
    if ((rezDirectoryPath == NULL) || (strcmp(rezDirectoryPath, "") == 0))
    {
        return rezArchive->rootDirectory;
    }

    return WAP_GetRezDirectoryFromRezDirectory(rezArchive->rootDirectory, rezDirectoryPath);
}

RezDirectory* WAP_GetRezDirectoryFromRezDirectory(RezDirectory* rezDirectory, const char* rezDirectoryPath)
{
    // Check validity
    if (rezDirectory == NULL)
    {
        return NULL;
    }

    // Transform directory path to lower case
    std::string path = rezDirectoryPath;
    std::transform(path.begin(), path.end(), path.begin(), (int(*)(int)) std::tolower);

    // Get path to searched directory in form of tokens, each representing directory
    std::vector<std::string> directoriesTokens = SplitStringIntoTokens(path.c_str(), directorySeparator);
    if (directoriesTokens.empty())
    {
        return rezDirectory;
    }

    RezDirectory* currentDirectory = rezDirectory;
    for (auto rezDirectoryName : directoriesTokens)
    {
        if (currentDirectory == NULL)
        {
            return NULL;
        }

        currentDirectory = GetChildDirectory(currentDirectory, rezDirectoryName);
    }

    return currentDirectory;
}

RezFile* WAP_GetRezFileFromRezArchive(RezArchive* rezArchive, const char* rezFilePath)
{
    static std::mutex mutex;

    // Check if we got valid input
    if ((rezArchive == NULL) || (rezArchive->rootDirectory == NULL) ||
        (rezFilePath == NULL) || (strlen(rezFilePath) == 0))
    {
        return NULL;
    }

    return WAP_GetRezFileFromRezDirectory(rezArchive->rootDirectory, rezFilePath);

    //--- Remnants of the past, possible optimalization for the future, saves ~3 microseconds upon each lookup

    // We always start from root. Make it easier for users to be able to
    // specify path both as "LEVEL1/IMAGES/ASDF.PID" same as "/LEVEL1/IMAGES/ASDF.PID"
    /*std::string fileKey(rezFilePath);
    if (fileKey[0] != directorySeparator)
    {
        fileKey.insert(0, 1, directorySeparator);
    }
    
    // Critical section
    std::lock_guard<std::mutex> lock(mutex);

    if (g_rezArchiveFileMap.count(rezArchive) == 0)
    {
        return NULL;
    }

    return (*g_rezArchiveFileMap[rezArchive])[std::string(fileKey)];*/
}

RezFile* WAP_GetRezFileFromRezDirectory(RezDirectory* rezDirectory, const char* rezFilePath)
{
    // Check if we got valid input
    if ((rezDirectory == NULL) || (rezDirectory->directoryContents == NULL) ||
        (rezFilePath == NULL) || (strlen(rezFilePath) == 0))
    {
        return NULL;
    }

    std::string fullFilePath(rezFilePath);

    // Transform file path to lower case
    std::transform(fullFilePath.begin(), fullFilePath.end(), fullFilePath.begin(), (int(*)(int)) std::tolower);

    size_t fileNamePos = fullFilePath.find_last_of(directorySeparator);
    // In case rezFilePath is only filename, like CLAW.PID and not /CLAW/IMAGE/CLAW.PID
    if (fileNamePos == std::string::npos)
    {
        return GetChildFile(rezDirectory, std::string(fullFilePath.c_str()));
    }

    std::string fullFileName = fullFilePath.substr(fileNamePos + 1);
    std::string directoryPath = fullFilePath.substr(0, fileNamePos);

    // Try to get directory in which searched file resides
    RezDirectory* searchedFileDirectory = WAP_GetRezDirectoryFromRezDirectory(rezDirectory, directoryPath.c_str());
    if (searchedFileDirectory == NULL)
    {
        return NULL;
    }

    // Try to retrieve file from its directory
    return GetChildFile(searchedFileDirectory, fullFileName);
}

static void RegisterRezArchiveFile(RezArchive* rezArchive, FILE* file)
{
    // Create loaded REZ file entry
    RezArchiveFileEntry* rezArchiveFileEntry = new RezArchiveFileEntry;
    rezArchiveFileEntry->rezArchive = rezArchive;
    rezArchiveFileEntry->file = file;

    g_rezArchiveFileEntryMap.insert(std::pair<RezArchive*, RezArchiveFileEntry*>(rezArchive, rezArchiveFileEntry));
}

static void UnregisterRezArchiveFile(RezArchive* rezArchive)
{
    // First check if there is given rez archive registered
    if (g_rezArchiveFileEntryMap.count(rezArchive) != 0)
    {
        // Unregister loaded REZ file entry
        RezArchiveFileEntry* rezArchiveFileEntry = g_rezArchiveFileEntryMap[rezArchive];
        fclose(rezArchiveFileEntry->file);
        delete rezArchiveFileEntry;
        rezArchiveFileEntry = NULL;
        g_rezArchiveFileEntryMap.erase(rezArchive);
    }
}

static std::string GetRezFileFullPath(RezFile* rezFile)
{
    if (rezFile == NULL)
    {
        return "";
    }

    std::string dirPath;

    RezDirectory* parentDir = rezFile->parent;
    while (parentDir != NULL)
    {
        dirPath = std::string(parentDir->name) + (char)directorySeparator + dirPath;
        parentDir = parentDir->parent;
    }

    std::string fullPath = dirPath + rezFile->name + '.' + rezFile->extension;

    return fullPath;
}

void FillRezFileMapWithDirectoryFiles(RezFileVec*& rezFileVec, RezDirectory* rezDirectory)
{
    if (rezDirectory->directoryContents == NULL)
    {
        return;
    }
    
    for (uint32_t fileIdx = 0; fileIdx < rezDirectory->directoryContents->rezFilesCount; fileIdx++)
    {
        RezFile* rezFile = rezDirectory->directoryContents->rezFiles[fileIdx];

        rezFileVec->push_back(rezFile);
    }

    for (uint32_t dirIdx = 0; dirIdx < rezDirectory->directoryContents->rezDirectoriesCount; dirIdx++)
    {
        FillRezFileMapWithDirectoryFiles(rezFileVec, rezDirectory->directoryContents->rezDirectories[dirIdx]);
    }
}

static void CreateRezArchiveFileMap(RezArchive* rezArchive)
{
    if (g_rezArchiveFilesMap.count(rezArchive) != 0)
    {
        return;
    }

    RezFileVec* rezFileVec = new RezFileVec;
    g_rezArchiveFilesMap.insert(std::make_pair(rezArchive, rezFileVec));

    RezDirectory* rootDirectory = rezArchive->rootDirectory;
    
    FillRezFileMapWithDirectoryFiles(rezFileVec, rootDirectory);
}

void DestroyRezArchiveFileMap(RezArchive* rezArchive)
{
    if (g_rezArchiveFilesMap.count(rezArchive) == 0)
    {
        return;
    }

    RezFileVec* rezFileVec = g_rezArchiveFilesMap[rezArchive];

    rezFileVec->clear();
    delete rezFileVec;
    g_rezArchiveFilesMap.erase(rezArchive);
    rezFileVec = NULL;
}

RezFile* WAP_GetRezFileFromFileIdx(RezArchive* rezArchive, uint32_t rezFileIdx)
{
    if (g_rezArchiveFilesMap.count(rezArchive) == 0)
    {
        return NULL;
    }

    return g_rezArchiveFilesMap[rezArchive]->at(rezFileIdx);
}

uint32_t WAP_GetRezFilesCount(RezArchive* rezArchive)
{
    if (g_rezArchiveFilesMap.count(rezArchive) == 0)
    {
        return 0;
    }

    return g_rezArchiveFilesMap[rezArchive]->size();
}

static void ReadRezDirectory(RezArchive*& rezArchive, RezDirectory* rezDirectory, const RezIndex& index)
{
    uint32_t i;
    uint32_t currentOffset = rezDirectory->offset;
    // Keeps track of how many more bytes need to be read in this directory - it
    // specifies how much more of files/directories are remaining to be read
    int32_t remainingBytes = (int32_t)rezDirectory->size;

    // Vectors which temporarily store loaded rez directories and files
    std::vector<RezDirectory*> loadedRezDirectories;
    std::vector<RezFile*> loadedRezFiles;

    while (remainingBytes > 0)
    {
        uint32_t bytesRead = 0;
        uint32_t isDirectoryFlag;
        // This directory contains something, make sure directory contents are allocated
        if (rezDirectory->directoryContents == NULL)
        {
            rezDirectory->directoryContents = new RezDirectoryContents;
            // Initialize to default values
            (*rezDirectory->directoryContents) = { 0 };
        }
        // Determine whether next element is file or another directory
        index.Read(&isDirectoryFlag, currentOffset);
        if (isDirectoryFlag)
        {
            // Create new rez directory
            RezDirectory* newRezDirectory = new RezDirectory;
            (*newRezDirectory) = { 0 };
            newRezDirectory->parent = rezDirectory;

            loadedRezDirectories.emplace_back(newRezDirectory);

            index.Read(&(newRezDirectory->offset), currentOffset + 4);
            index.Read(&(newRezDirectory->size), currentOffset + 8);
            index.Read(&(newRezDirectory->dateAndTime), currentOffset + 12);

            std::string directoryName = index.ReadName(currentOffset + 16);
            // Convert C++ string to char*
            newRezDirectory->name = StdStringToCharArray(directoryName);
            // Convert to lowercase to maintain consistency
            ToLower(newRezDirectory->name);

            bytesRead = 16 + directoryName.length() + 1;
            remainingBytes -= bytesRead;
            currentOffset += bytesRead;

            // Recursively read all directories
            ReadRezDirectory(rezArchive, newRezDirectory, index);
        }
        else
        {
            uint32_t unk;

            // Create new rez file
            RezFile* newRezFile = new RezFile;
            (*newRezFile) = { 0 };
            newRezFile->parent = rezDirectory;
            newRezFile->owner = rezArchive;

            loadedRezFiles.emplace_back(newRezFile);

            index.Read(&(newRezFile->offset), currentOffset + 4);
            index.Read(&(newRezFile->size), currentOffset + 8);
            index.Read(&(newRezFile->dateAndTime), currentOffset + 12);
            index.Read(&(newRezFile->fileId), currentOffset + 16);
            // Extension in reverse order
            index.Read(&newRezFile->extension, currentOffset + 20);
            std::reverse(newRezFile->extension, newRezFile->extension + strlen(newRezFile->extension));
            // Unknown dummy value
            index.Read(&unk, currentOffset + 24);

            std::string fileName = index.ReadName(currentOffset + 28);
            // Bare file name
            newRezFile->name = StdStringToCharArray(fileName);

            // Full filename with path, name and file extension
            std::string fileFullPath = GetRezFileFullPath(newRezFile);
            newRezFile->fullPathAndName = StdStringToCharArray(fileFullPath);

            // The name is followed by another NULL char
            bytesRead = 28 + fileName.length() + 1 + 1;
            remainingBytes -= bytesRead;
            currentOffset += bytesRead;

            // Convert everything to lower case to maintain consistency
            ToLower(newRezFile->name);
            ToLower(newRezFile->extension);
            ToLower(newRezFile->fullPathAndName);
        }
    }

    // Dont save anything to empty directories
    if (rezDirectory->directoryContents == NULL)
    {
        return;
    }

    // Allocate memory for loaded rez directories
    rezDirectory->directoryContents->rezDirectoriesCount = loadedRezDirectories.size();
    rezDirectory->directoryContents->rezDirectories = new RezDirectory*[loadedRezDirectories.size()];

    // Store loaded rez directories
    i = 0;
    for (auto rezDirectoryIter : loadedRezDirectories)
    {
        rezDirectory->directoryContents->rezDirectories[i] = rezDirectoryIter;
        i++;
    }

    // Allocate memory for loaded rez files
    rezDirectory->directoryContents->rezFilesCount = loadedRezFiles.size();
    rezDirectory->directoryContents->rezFiles = new RezFile*[loadedRezFiles.size()];

    // Store loaded rez files
    i = 0;
    for (auto rezFileIter : loadedRezFiles)
    {
        rezDirectory->directoryContents->rezFiles[i] = rezFileIter;
        i++;
    }
}

RezArchive* WAP_LoadRezArchive(const char* rezFilePath)
{
    FILE* file = fopen(rezFilePath, "rb");
    if (file == NULL)
    {
        return NULL;
    }
    // Ogni lettura prende gia' tutto quello che serve
    setvbuf(file, NULL, _IONBF, 0);

    fseek(file, 0, SEEK_END);
    const long actualLoadedFileSize = ftell(file);

    // Header (127 bytes), version, offset and size of the first directory
    const uint32_t headerSize = 127;
    char start[headerSize + 3 * sizeof(uint32_t)];
    if (!ReadBytes(file, 0, start, sizeof(start)))
    {
        fclose(file);
        return NULL;
    }

    RezArchive* rezArchive = new RezArchive;
    rezArchive->rootDirectory = new RezDirectory;
    // Initialize to default values
    (*rezArchive->rootDirectory) = { 0 };
    rezArchive->rootDirectory->name = StdStringToCharArray(std::string(""));
    memcpy(rezArchive->header, start, headerSize);
    memcpy(&rezArchive->version, start + headerSize, sizeof(uint32_t));
    memcpy(&rezArchive->rootDirectory->offset, start + headerSize + 4, sizeof(uint32_t));
    memcpy(&rezArchive->rootDirectory->size, start + headerSize + 8, sizeof(uint32_t));

    // Checksum, offset to last archive + its node size should == file size
    const uint32_t expectedRezArchiveSize = rezArchive->rootDirectory->offset + rezArchive->rootDirectory->size;
    // Cartelle e nomi stanno in fondo al file: in CLAW.REZ nell'ultimo mega
    const uint32_t indexSize = std::min<long>(actualLoadedFileSize, 4 * 1024 * 1024);
    RezIndex index;
    index.start = actualLoadedFileSize - indexSize;
    index.bytes.resize(indexSize);
    // If this check fails, we did not load valid REZ file
    if ((long)expectedRezArchiveSize != actualLoadedFileSize || !ReadBytes(file, index.start, &index.bytes[0], indexSize))
    {
        fclose(file);
        WAP_DestroyRezArchive(rezArchive);
        return NULL;
    }

    // Recursively read all directories
    ReadRezDirectory(rezArchive, rezArchive->rootDirectory, index);

    // Register loaded REZ archive file
    RegisterRezArchiveFile(rezArchive, file);

    // Create map of REZ files with key being their full file path
    CreateRezArchiveFileMap(rezArchive);
    return rezArchive;
}

static void DestroyRezDirectory(RezDirectory* rezDirectory)
{
    // Directory name is always set, delete
    delete[] rezDirectory->name;
    // Skip if there is nothing in this directory
    if (rezDirectory->directoryContents == NULL)
    {
        return;
    }

    // Recursively delete all sub directories
    for (int i = 0; i < rezDirectory->directoryContents->rezDirectoriesCount; i++)
    {
        DestroyRezDirectory(rezDirectory->directoryContents->rezDirectories[i]);
        delete rezDirectory->directoryContents->rezDirectories[i];
    }
    delete[] rezDirectory->directoryContents->rezDirectories;

    // Delete all files
    for (int i = 0; i < rezDirectory->directoryContents->rezFilesCount; i++)
    {
        WAP_FreeFileData(rezDirectory->directoryContents->rezFiles[i]);
        delete[] rezDirectory->directoryContents->rezFiles[i]->fullPathAndName;
        delete[] rezDirectory->directoryContents->rezFiles[i]->name;
        delete rezDirectory->directoryContents->rezFiles[i];
    }
    delete[] rezDirectory->directoryContents->rezFiles;

    // Delete directory contents metadata
    delete rezDirectory->directoryContents;
}

// Valgrind - "All heap blocks were freed -- no leaks are possible"
void WAP_DestroyRezArchive(RezArchive* rezArchive)
{
    // Unregister loaded REZ file entry
    UnregisterRezArchiveFile(rezArchive);

    DestroyRezDirectory(rezArchive->rootDirectory);

    // Clear file map associated with this archive
    DestroyRezArchiveFileMap(rezArchive);

    delete rezArchive->rootDirectory;
    delete rezArchive;
}

LIBWAP_API void WAP_SetDirectorySeparator(uint8_t separator)
{
    directorySeparator = separator;
}

LIBWAP_API uint8_t WAP_GetDirectorySeparator()
{
    return directorySeparator;
}