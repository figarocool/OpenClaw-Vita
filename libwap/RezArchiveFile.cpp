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
/**************************** STRUTTURE INTERNE *************************/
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

    // Un pezzo di archivio tenuto in memoria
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

// Un archivio aperto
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
/******************** DATI INTERNI **********************/
/*************************************************************************/

typedef std::vector<RezFile*> RezFileVec;

static std::map<RezArchive*, RezArchiveFileEntry*> g_rezArchiveFileEntryMap;
static std::map<RezFile*, char*> g_rezFileDataMap;
static std::map<RezArchive*, RezFileVec*> g_rezArchiveFilesMap;

uint8_t directorySeparator = '/';

/*************************************************************************/
/*************************** FUNZIONI DI AIUTO ****************************/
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

    // Controlla che sia valido
    if ((input == NULL) || (inputLength == 0))
    {
        // Restituisce un elenco vuoto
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

    // Aggiunge l'ultimo pezzo, se c'e'
    if (token.length() > 0)
    {
        tokensVector.push_back(token);
    }

    return tokensVector;
}

// Mette le lettere minuscole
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
/************************** FUNZIONI PUBBLICHE **************************/
/*************************************************************************/

char* WAP_GetRezFileData(RezFile* rezFile)
{
    // Controlla i dati ricevuti
    if ((rezFile == NULL) || (rezFile->owner == NULL))
    {
        return NULL;
    }

    // Guarda se il file e' gia' stato letto
    if (g_rezFileDataMap.count(rezFile) != 0)
    {
        return g_rezFileDataMap[rezFile];
    }
    else
    {
        // E' la prima volta: prende la memoria e lo carica

        // Guarda se l'archivio e' aperto
        if (g_rezArchiveFileEntryMap.count(rezFile->owner) == 0)
        {
            return NULL;
        }

        RezArchiveFileEntry* rezArchiveFileEntry = g_rezArchiveFileEntryMap[rezFile->owner];

        std::lock_guard<std::mutex> lock(rezArchiveFileEntry->mutex);

        // Va al punto giusto dell'archivio e legge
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
    // Controlla che sia valido
    if (rezFile == NULL)
    {
        return;
    }

    // Guarda se i dati del file sono caricati
    if (g_rezFileDataMap.count(rezFile) == 0)
    {
        // Niente da fare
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

    // Controlla che sia valido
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

    // Controlla che sia valido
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
    // Controlla i dati ricevuti
    if (rezArchive == NULL)
    {
        return NULL;
    }

    // Senza percorso restituisce la cartella principale
    if ((rezDirectoryPath == NULL) || (strcmp(rezDirectoryPath, "") == 0))
    {
        return rezArchive->rootDirectory;
    }

    return WAP_GetRezDirectoryFromRezDirectory(rezArchive->rootDirectory, rezDirectoryPath);
}

RezDirectory* WAP_GetRezDirectoryFromRezDirectory(RezDirectory* rezDirectory, const char* rezDirectoryPath)
{
    // Controlla che sia valido
    if (rezDirectory == NULL)
    {
        return NULL;
    }

    // Mette il percorso in minuscolo
    std::string path = rezDirectoryPath;
    std::transform(path.begin(), path.end(), path.begin(), (int(*)(int)) std::tolower);

    // Divide il percorso nelle sue cartelle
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

    // Controlla i dati ricevuti
    if ((rezArchive == NULL) || (rezArchive->rootDirectory == NULL) ||
        (rezFilePath == NULL) || (strlen(rezFilePath) == 0))
    {
        return NULL;
    }

    return WAP_GetRezFileFromRezDirectory(rezArchive->rootDirectory, rezFilePath);

    // --- Vecchia versione, forse utile un giorno: risparmia circa 3 milionesimi di secondo a ricerca

    // Si parte sempre dalla cartella principale, quindi vanno bene
    // sia "LEVEL1/IMAGES/ASDF.PID" sia "/LEVEL1/IMAGES/ASDF.PID"
    /*std::string fileKey(rezFilePath);
    if (fileKey[0] != directorySeparator)
    {
        fileKey.insert(0, 1, directorySeparator);
    }
    
    // Un thread alla volta
    std::lock_guard<std::mutex> lock(mutex);

    if (g_rezArchiveFileMap.count(rezArchive) == 0)
    {
        return NULL;
    }

    return (*g_rezArchiveFileMap[rezArchive])[std::string(fileKey)];*/
}

RezFile* WAP_GetRezFileFromRezDirectory(RezDirectory* rezDirectory, const char* rezFilePath)
{
    // Controlla i dati ricevuti
    if ((rezDirectory == NULL) || (rezDirectory->directoryContents == NULL) ||
        (rezFilePath == NULL) || (strlen(rezFilePath) == 0))
    {
        return NULL;
    }

    std::string fullFilePath(rezFilePath);

    // Mette il percorso in minuscolo
    std::transform(fullFilePath.begin(), fullFilePath.end(), fullFilePath.begin(), (int(*)(int)) std::tolower);

    size_t fileNamePos = fullFilePath.find_last_of(directorySeparator);
    // Nel caso sia solo un nome, come CLAW.PID e non /CLAW/IMAGE/CLAW.PID
    if (fileNamePos == std::string::npos)
    {
        return GetChildFile(rezDirectory, std::string(fullFilePath.c_str()));
    }

    std::string fullFileName = fullFilePath.substr(fileNamePos + 1);
    std::string directoryPath = fullFilePath.substr(0, fileNamePos);

    // Cerca la cartella del file
    RezDirectory* searchedFileDirectory = WAP_GetRezDirectoryFromRezDirectory(rezDirectory, directoryPath.c_str());
    if (searchedFileDirectory == NULL)
    {
        return NULL;
    }

    // Cerca il file nella sua cartella
    return GetChildFile(searchedFileDirectory, fullFileName);
}

static void RegisterRezArchiveFile(RezArchive* rezArchive, FILE* file)
{
    // Segna l'archivio come aperto
    RezArchiveFileEntry* rezArchiveFileEntry = new RezArchiveFileEntry;
    rezArchiveFileEntry->rezArchive = rezArchive;
    rezArchiveFileEntry->file = file;

    g_rezArchiveFileEntryMap.insert(std::pair<RezArchive*, RezArchiveFileEntry*>(rezArchive, rezArchiveFileEntry));
}

static void UnregisterRezArchiveFile(RezArchive* rezArchive)
{
    // Prima guarda se l'archivio e' aperto
    if (g_rezArchiveFileEntryMap.count(rezArchive) != 0)
    {
        // Toglie l'archivio da quelli aperti
        RezArchiveFileEntry* rezArchiveFileEntry = g_rezArchiveFileEntryMap[rezArchive];
        fclose(rezArchiveFileEntry->file);
        delete rezArchiveFileEntry;
        rezArchiveFileEntry = NULL;
        g_rezArchiveFileEntryMap.erase(rezArchive);
    }
}

// Percorso completo del file, risalendo di cartella in cartella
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

// Aggiunge i file della cartella e di quelle che contiene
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

// Prepara l'elenco di tutti i file dell'archivio, una volta sola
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

// Libera l'elenco dei file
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

// Un file dell'archivio, dato il suo numero
RezFile* WAP_GetRezFileFromFileIdx(RezArchive* rezArchive, uint32_t rezFileIdx)
{
    if (g_rezArchiveFilesMap.count(rezArchive) == 0)
    {
        return NULL;
    }

    return g_rezArchiveFilesMap[rezArchive]->at(rezFileIdx);
}

// Quanti file ci sono nell'archivio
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
    // Quanti byte restano da leggere in questa cartella,
    // cioe' quanti file e cartelle mancano
    int32_t remainingBytes = (int32_t)rezDirectory->size;

    // File e cartelle letti finora
    std::vector<RezDirectory*> loadedRezDirectories;
    std::vector<RezFile*> loadedRezFiles;

    while (remainingBytes > 0)
    {
        uint32_t bytesRead = 0;
        uint32_t isDirectoryFlag;
        // La cartella non e' vuota: il suo contenuto deve avere la memoria
        if (rezDirectory->directoryContents == NULL)
        {
            rezDirectory->directoryContents = new RezDirectoryContents;
            // Mette i valori di partenza
            (*rezDirectory->directoryContents) = { 0 };
        }
        // Guarda se il prossimo e' un file o una cartella
        index.Read(&isDirectoryFlag, currentOffset);
        if (isDirectoryFlag)
        {
            // Crea la cartella
            RezDirectory* newRezDirectory = new RezDirectory;
            (*newRezDirectory) = { 0 };
            newRezDirectory->parent = rezDirectory;

            loadedRezDirectories.emplace_back(newRezDirectory);

            index.Read(&(newRezDirectory->offset), currentOffset + 4);
            index.Read(&(newRezDirectory->size), currentOffset + 8);
            index.Read(&(newRezDirectory->dateAndTime), currentOffset + 12);

            std::string directoryName = index.ReadName(currentOffset + 16);
            // Da testo C++ a char*
            newRezDirectory->name = StdStringToCharArray(directoryName);
            // In minuscolo, come tutto il resto
            ToLower(newRezDirectory->name);

            bytesRead = 16 + directoryName.length() + 1;
            remainingBytes -= bytesRead;
            currentOffset += bytesRead;

            // Legge anche le cartelle dentro
            ReadRezDirectory(rezArchive, newRezDirectory, index);
        }
        else
        {
            uint32_t unk;

            // Crea il file
            RezFile* newRezFile = new RezFile;
            (*newRezFile) = { 0 };
            newRezFile->parent = rezDirectory;
            newRezFile->owner = rezArchive;

            loadedRezFiles.emplace_back(newRezFile);

            index.Read(&(newRezFile->offset), currentOffset + 4);
            index.Read(&(newRezFile->size), currentOffset + 8);
            index.Read(&(newRezFile->dateAndTime), currentOffset + 12);
            index.Read(&(newRezFile->fileId), currentOffset + 16);
            // Tipo del file, scritto al contrario
            index.Read(&newRezFile->extension, currentOffset + 20);
            std::reverse(newRezFile->extension, newRezFile->extension + strlen(newRezFile->extension));
            // Valore di cui non si conosce l'uso
            index.Read(&unk, currentOffset + 24);

            std::string fileName = index.ReadName(currentOffset + 28);
            // Solo il nome
            newRezFile->name = StdStringToCharArray(fileName);

            // Nome completo: percorso, nome e tipo
            std::string fileFullPath = GetRezFileFullPath(newRezFile);
            newRezFile->fullPathAndName = StdStringToCharArray(fileFullPath);

            // Dopo il nome c'e' un altro zero
            bytesRead = 28 + fileName.length() + 1 + 1;
            remainingBytes -= bytesRead;
            currentOffset += bytesRead;

            // Tutto in minuscolo, per uniformita'
            ToLower(newRezFile->name);
            ToLower(newRezFile->extension);
            ToLower(newRezFile->fullPathAndName);
        }
    }

    // Nelle cartelle vuote non salva niente
    if (rezDirectory->directoryContents == NULL)
    {
        return;
    }

    // Prende la memoria per le cartelle
    rezDirectory->directoryContents->rezDirectoriesCount = loadedRezDirectories.size();
    rezDirectory->directoryContents->rezDirectories = new RezDirectory*[loadedRezDirectories.size()];

    // Salva le cartelle lette
    i = 0;
    for (auto rezDirectoryIter : loadedRezDirectories)
    {
        rezDirectory->directoryContents->rezDirectories[i] = rezDirectoryIter;
        i++;
    }

    // Prende la memoria per i file
    rezDirectory->directoryContents->rezFilesCount = loadedRezFiles.size();
    rezDirectory->directoryContents->rezFiles = new RezFile*[loadedRezFiles.size()];

    // Salva i file letti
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

    // Intestazione (127 byte), versione, posizione e lunghezza della prima cartella
    const uint32_t headerSize = 127;
    char start[headerSize + 3 * sizeof(uint32_t)];
    if (!ReadBytes(file, 0, start, sizeof(start)))
    {
        fclose(file);
        return NULL;
    }

    RezArchive* rezArchive = new RezArchive;
    rezArchive->rootDirectory = new RezDirectory;
    // Mette i valori di partenza
    (*rezArchive->rootDirectory) = { 0 };
    rezArchive->rootDirectory->name = StdStringToCharArray(std::string(""));
    memcpy(rezArchive->header, start, headerSize);
    memcpy(&rezArchive->version, start + headerSize, sizeof(uint32_t));
    memcpy(&rezArchive->rootDirectory->offset, start + headerSize + 4, sizeof(uint32_t));
    memcpy(&rezArchive->rootDirectory->size, start + headerSize + 8, sizeof(uint32_t));

    // Controllo: posizione dell'ultima parte piu' la sua lunghezza deve dare la lunghezza del file
    const uint32_t expectedRezArchiveSize = rezArchive->rootDirectory->offset + rezArchive->rootDirectory->size;
    // Cartelle e nomi stanno in fondo al file: in CLAW.REZ nell'ultimo mega
    const uint32_t indexSize = std::min<long>(actualLoadedFileSize, 4 * 1024 * 1024);
    RezIndex index;
    index.start = actualLoadedFileSize - indexSize;
    index.bytes.resize(indexSize);
    // Se non torna, non e' un archivio REZ valido
    if ((long)expectedRezArchiveSize != actualLoadedFileSize || !ReadBytes(file, index.start, &index.bytes[0], indexSize))
    {
        fclose(file);
        WAP_DestroyRezArchive(rezArchive);
        return NULL;
    }

    // Legge anche le cartelle dentro
    ReadRezDirectory(rezArchive, rezArchive->rootDirectory, index);

    // Aggiunge l'archivio a quelli aperti
    RegisterRezArchiveFile(rezArchive, file);

    // Elenco dei file, cercabili dal percorso completo
    CreateRezArchiveFileMap(rezArchive);
    return rezArchive;
}

static void DestroyRezDirectory(RezDirectory* rezDirectory)
{
    // Il nome della cartella c'e' sempre: lo libera
    delete[] rezDirectory->name;
    // Se la cartella e' vuota la salta
    if (rezDirectory->directoryContents == NULL)
    {
        return;
    }

    // Libera anche tutte le cartelle dentro
    for (int i = 0; i < rezDirectory->directoryContents->rezDirectoriesCount; i++)
    {
        DestroyRezDirectory(rezDirectory->directoryContents->rezDirectories[i]);
        delete rezDirectory->directoryContents->rezDirectories[i];
    }
    delete[] rezDirectory->directoryContents->rezDirectories;

    // Libera tutti i file
    for (int i = 0; i < rezDirectory->directoryContents->rezFilesCount; i++)
    {
        WAP_FreeFileData(rezDirectory->directoryContents->rezFiles[i]);
        delete[] rezDirectory->directoryContents->rezFiles[i]->fullPathAndName;
        delete[] rezDirectory->directoryContents->rezFiles[i]->name;
        delete rezDirectory->directoryContents->rezFiles[i];
    }
    delete[] rezDirectory->directoryContents->rezFiles;

    // Libera i dati della cartella
    delete rezDirectory->directoryContents;
}

// Provato con Valgrind: tutta la memoria viene liberata
void WAP_DestroyRezArchive(RezArchive* rezArchive)
{
    // Toglie l'archivio da quelli aperti
    UnregisterRezArchiveFile(rezArchive);

    DestroyRezDirectory(rezArchive->rootDirectory);

    // Svuota l'elenco dei file di questo archivio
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