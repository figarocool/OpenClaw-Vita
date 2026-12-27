#ifndef TEST_PLAYER_H_
#define TEST_PLAYER_H_

#include <SDL2/SDL.h>
#include <string>
#include <vector>

#include "../Interfaces.h"
#include "../Util/Point.h"

// Giocatore automatico per le prove di velocita': attraversa tutto il livello, passa accanto a ogni
// oggetto, combatte ogni nemico e alla fine chiude il gioco. Non cammina davvero: vola da un posto
// all'altro alla velocita' di una corsa, cosi' lo schermo scorre come in una partita e non si perde mai.
// Si accende sulla Vita con il file gioca.txt nella cartella del gioco, su PC con OPENCLAW_GIOCA.
// Dentro ci va "SECONDI POSTO VELOCE": quanto giocare (0 = tutto il livello), da quale posto partire
// e, solo sulla Vita, 1 per non aspettare lo schermo (si cercano i fotogrammi LUNGO in meno tempo).
class TestPlayer
{
public:
    static TestPlayer& Get();

    bool IsActive() const { return m_bActive; }
    // Prova veloce sulla Vita: gli stessi passi di gioco, ma senza aspettare lo schermo fra uno e l'altro
    bool IsFast() const { return m_bActive && m_bFast; }
    // Prima di ogni giro. Falso quando ha finito il livello
    bool Update(uint32_t msDiff);

private:
    // Un posto dove andare
    struct Place
    {
        Point position;
        uint32_t enemyId;       // 0 se non e' un nemico
        std::string name;
    };

    TestPlayer();
    void PlanRoute(const Point& start);
    void Press(SDL_Keycode key, bool bDown);
    void ReleaseAll();
    void Fight(uint32_t msDiff);

    bool m_bActive = false;
    bool m_bPlanned = false;
    bool m_bFast = false;
    std::vector<Place> m_Route;
    size_t m_Next = 0;
    int m_FightTime = -1;       // -1 = sta volando
    int m_DeadTime = 0;
    int m_Time = 0;
    int m_MaxSeconds = 0;       // 0 = fino alla fine del livello
    uint32_t m_LastSeenActor = 0;
    int m_FirstPlace = 0;
    int m_Killed = 0, m_Enemies = 0;
    Point m_Position;
    std::vector<SDL_Keycode> m_Held;
};

#endif
