#ifndef __SMACKER_DECODER_H__
#define __SMACKER_DECODER_H__

#include <stdint.h>
#include <stdio.h>
#include <string>
#include <vector>

// Legge i filmati Smacker (SMK2 / SMK4), quelli tra un capitolo e l'altro.
// Le immagini escono a 256 colori, l'audio (solo la traccia 0) senza compressione.
//
// Il filmato puo' stare dentro un altro file (per esempio CLAW.FEC), quindi si dice dove comincia.
class SmackerDecoder
{
public:
    SmackerDecoder();
    ~SmackerDecoder();

    bool Open(const std::string& filePath, uint64_t offset = 0);
    void Close();
    bool IsOpen() const { return m_pFile != NULL; }

    // Legge la prossima immagine. Falso se sono finite o c'e' un errore
    bool DecodeNextFrame();

    // Legge l'audio di quell'immagine (traccia 0) e lo aggiunge in fondo, nel formato detto dalle funzioni GetAudio*.
    // Di solito l'audio e' scritto in anticipo sulle immagini, quindi si legge per conto suo.
    bool DecodeFrameAudio(int frameIdx, std::vector<uint8_t>& outPcm);

    int GetWidth() const { return m_Width; }
    int GetHeight() const { return m_Height; }
    int GetFrameCount() const { return m_FrameCount; }
    // Numero dell'ultima immagine letta, -1 se non ce n'e' ancora
    int GetCurrentFrame() const { return m_CurrentFrame; }
    double GetFramesPerSecond() const { return m_Fps; }

    // Un numero di colore per ogni punto (larghezza * altezza)
    const uint8_t* GetFrameData() const { return m_Frame.data(); }
    // 256 colori in rosso, verde e blu
    const uint8_t* GetPalette() const { return m_Palette; }

    bool HasAudio() const { return m_AudioRate != 0; }
    int GetAudioRate() const { return m_AudioRate; }
    int GetAudioChannels() const { return m_AudioChannels; }
    int GetAudioBitsPerSample() const { return m_AudioBits; }

    // Lunghezza di tutto il filmato in byte
    static bool GetStreamSize(FILE* pFile, uint64_t offset, uint64_t& outSize);

private:
    // Albero di Huffman scritto in fila. Le voci con il segno NODE dicono quanto e' lungo
    // il loro ramo sinistro, le altre contengono il valore.
    typedef std::vector<uint32_t> HuffTree;

    // Un albero dei codici del filmato, con gli ultimi tre valori usati
    struct BigTree
    {
        HuffTree tree;
        int last[3];
    };

    class BitReader;

    bool ReadHeaderTrees(const std::vector<uint8_t>& treeData);
    static bool ReadByteTree(BitReader& reader, HuffTree& tree);
    static bool ReadByteTreeRecursive(BitReader& reader, HuffTree& tree, int depth);
    static bool ReadBigTree(BitReader& reader, BigTree& bigTree);
    static bool ReadBigTreeRecursive(BitReader& reader, BigTree& bigTree, const HuffTree& lowTree,
        const HuffTree& highTree, const int escapes[3], int depth);
    static uint32_t DecodeValue(BitReader& reader, const HuffTree& tree);
    static uint32_t DecodeBigValue(BitReader& reader, BigTree& bigTree);
    static void ResetBigTreeCache(BigTree& bigTree);

    void DecodePalette(const uint8_t* pData, size_t size);
    void DecodeVideo(const uint8_t* pData, size_t size);
    bool DecodeAudioChunk(const uint8_t* pData, size_t size, std::vector<uint8_t>& outPcm);

    bool ReadAt(uint64_t position, void* pDest, size_t size);

    FILE* m_pFile;
    uint64_t m_Offset;

    bool m_bIsVersion4;
    int m_Width;
    int m_Height;
    int m_FrameCount;
    double m_Fps;
    uint32_t m_Flags;

    uint32_t m_AudioFlags;
    int m_AudioRate;
    int m_AudioChannels;
    int m_AudioBits;

    std::vector<uint32_t> m_FrameSizes;
    std::vector<uint8_t> m_FrameTypes;
    std::vector<uint64_t> m_FrameOffsets;

    BigTree m_MMapTree;
    BigTree m_MClrTree;
    BigTree m_FullTree;
    BigTree m_TypeTree;

    int m_CurrentFrame;
    std::vector<uint8_t> m_Frame;
    uint8_t m_Palette[256 * 3];
    std::vector<uint8_t> m_FrameBuffer;
};

#endif
