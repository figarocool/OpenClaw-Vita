#ifndef DIALOGS_H_
#define DIALOGS_H_

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <functional>
#include <string>
#include <vector>

#include "../SharedDefines.h"

class Image;

// Finestre del menu: titolo, elenchi, caselle di testo e pulsanti.
// Le misure sono in punti dello schermo da 640x480; le finestre si muovono con tastiera, mouse e joypad.
class Dialog
{
public:
    enum Style
    {
        Style_Stone,    // pietra grigia, le finestre del menu
        Style_Plain     // grigio liscio, le finestre della gara
    };
    enum Align { Align_Left, Align_Center, Align_Right };

    // Grandezza nelle unita' delle finestre di Windows: 1,5 punti in larghezza e 1,625 in altezza
    Dialog(Style style, int width, int height);
    virtual ~Dialog() { }

    // Quello che contiene. Anche qui posizioni e misure sono in unita' di Windows
    int AddTitle(const std::string& text, int x, int y, int width, int height);
    int AddLabel(const std::string& text, int x, int y, int width, Align align = Align_Left);
    int AddGroup(const std::string& text, int x, int y, int width, int height);
    // Le immagini una dopo l'altra, ognuna con quanto resta (in millesimi). La posizione e' il centro
    typedef std::vector<std::pair<std::string, int> > IconFrames;
    int AddIcon(const IconFrames& frames, int x, int y);
    int AddButton(const std::string& text, int x, int y, int width, int height);
    int AddList(int x, int y, int width, int height);
    int AddEdit(const std::string& text, int x, int y, int width, int height, size_t maxLength);
    // Una riga con piu' scelte: destra e sinistra per cambiarla
    int AddCombo(const std::vector<std::string>& items, int x, int y, int width);
    int AddCheckBox(const std::string& text, bool bChecked, int x, int y, int width);

    // Come una casella, ma se ne puo' scegliere una sola nella finestra
    int AddRadio(const std::string& text, bool bChecked, int x, int y, int width);

    // Pulsanti premuti da Invio e da Esc
    void SetDefaultButton(int id) { m_DefaultButton = id; }
    void SetCancelButton(int id) { m_CancelButton = id; }

    const std::string& GetText(int id) const { return m_Controls[id].m_Text; }
    void SetText(int id, const std::string& text);
    void SetItems(int id, const std::vector<std::string>& items, int selected);
    // Aggiunge righe in fondo e scorre fino all'ultima
    void AppendItem(int id, const std::string& item);
    int GetSelected(int id) const { return m_Controls[id].m_Selected; }
    void Select(int id, int item);
    bool IsChecked(int id) const { return m_Controls[id].m_bChecked; }
    void SetEnabled(int id, bool bEnabled);
    void SetVisible(int id, bool bVisible);
    void SetFocus(int id);
    int GetFocus() const { return m_Focus; }

    void Close() { m_bClosed = true; }
    bool IsClosed() const { return m_bClosed; }
    // Sfondo della gara dietro la finestra al posto del menu
    void SetFullScreenImage(const std::string& path) { m_FullScreenImage = path; }

    void Update(uint32 msDiff);
    void Render(SDL_Renderer* pRenderer, const Point& scale);
    void OnEvent(SDL_Event& evt, const Point& scale);

protected:
    // Un pulsante premuto, una scelta cambiata, Invio in una casella di testo
    virtual void OnPressed(int id) { }
    virtual void OnChanged(int id) { }
    virtual bool OnEnterInEdit(int id) { return false; }
    virtual void OnUpdate(uint32 msDiff) { }

private:
    enum Type { Type_Title, Type_Label, Type_Group, Type_Icon, Type_Button, Type_List, Type_Edit, Type_Combo, Type_CheckBox };

    // Un elemento della finestra: scritta, bottone, elenco...
    struct Control
    {
        Type m_Type;
        SDL_Rect m_Rect;
        std::string m_Text;
        Align m_Align = Align_Left;
        std::vector<std::string> m_Items;
        int m_Selected = 0;
        int m_Top = 0;              // prima riga che si vede
        size_t m_MaxLength = 0;
        bool m_bChecked = false;
        bool m_bRadio = false;
        bool m_bEnabled = true;
        bool m_bVisible = true;
        std::vector<shared_ptr<Image> > m_Frames;
        std::vector<int> m_FrameTimes;
    };

    int Add(Type type, const std::string& text, int x, int y, int width, int height);
    bool CanFocus(int id) const;
    void MoveFocus(int direction);
    void MoveSelection(Control& control, int id, int step);
    void Press(int id);
    void Toggle(int id);
    int GetRowsCount(const Control& control) const;
    void ShowSelected(Control& control);
    void OnKey(SDL_Keycode key);
    void OnClick(int x, int y);

    void RenderControl(SDL_Renderer* pRenderer, const Point& scale, int id);

    Style m_Style;
    SDL_Rect m_Rect;
    std::vector<Control> m_Controls;
    int m_Focus;
    int m_DefaultButton;
    int m_CancelButton;
    bool m_bClosed;
    bool m_bReplaceText;        // il prossimo testo sostituisce quello che c'era (tastiera della Vita)
    uint32 m_Time;
    std::string m_FullScreenImage;
};

// Finestra con una scritta e un pulsante OK
class MessageDialog : public Dialog
{
public:
    MessageDialog(const std::string& text, Style style = Style_Stone);

private:
    virtual void OnPressed(int id) override { Close(); }
};

// Domanda con Yes e No
class QuestionDialog : public Dialog
{
public:
    QuestionDialog(const std::string& title, const std::string& text, std::function<void()> onYes);

private:
    virtual void OnPressed(int id) override;

    int m_Yes;
    std::function<void()> m_OnYes;
};

// Le finestre aperte, una sopra l'altra: solo l'ultima ascolta i comandi
class DialogStack
{
public:
    static DialogStack& Get();

    void Open(shared_ptr<Dialog> pDialog);
    bool IsOpen() const { return !m_Dialogs.empty(); }
    void CloseAll();

    void Update(uint32 msDiff);
    void Render(SDL_Renderer* pRenderer, const Point& scale);
    // true se l'evento e' servito a una finestra
    bool OnEvent(SDL_Event& evt, const Point& scale);

private:
    void RemoveClosed();

    std::vector<shared_ptr<Dialog> > m_Dialogs;
};

// Scritte con il carattere delle finestre. La posizione e' in punti da 640x480
namespace DialogText
{
    int GetHeight();
    int GetWidth(const std::string& text, const Point& scale);
    void Render(SDL_Renderer* pRenderer, const Point& scale, const std::string& text, int x, int y, SDL_Color color, bool bBold = false);
}

#endif
