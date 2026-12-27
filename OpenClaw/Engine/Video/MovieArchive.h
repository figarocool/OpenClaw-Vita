#ifndef __MOVIE_ARCHIVE_H__
#define __MOVIE_ARCHIVE_H__

#include <stdint.h>
#include <string>
#include <vector>

class SmackerDecoder;

// I filmati stanno tutti in MOVIES/CLAW.FEC. L'indice del file e' cifrato ma i filmati Smacker no,
// quindi si trovano cercando dove cominciano.
// Sono numerati nell'ordine in cui stanno nel file:
//  0 - logo Monolith, 1 - introduzione, 2..9 - filmati tra i capitoli (l'ultimo e' il finale)
// Un file .SMK da solo vale come un archivio con un filmato.
class MovieArchive
{
public:
    bool Open(const std::string& filePath);
    bool IsOpen() const { return !m_MovieOffsets.empty(); }

    int GetMovieCount() const { return (int)m_MovieOffsets.size(); }
    bool OpenMovie(int movieIdx, SmackerDecoder& decoder) const;

private:
    std::string m_FilePath;
    std::vector<uint64_t> m_MovieOffsets;
};

#endif
