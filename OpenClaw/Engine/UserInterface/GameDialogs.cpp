#include "GameDialogs.h"

#include "Dialogs.h"
#include "../GameApp/BaseGameApp.h"
#include "../GameApp/CustomLevels.h"

//=================================================================================================
// Load Custom Level
//=================================================================================================

class CustomLevelDialog : public Dialog
{
public:
    CustomLevelDialog()
        :
        Dialog(Style_Stone, 177, 157),
        m_Levels(CustomLevels::GetAll())
    {
        AddTitle("Load Custom Level", 7, 7, 163, 10);
        m_List = AddList(7, 23, 163, 61);
        static const char* const LABELS[] = { "Name:", "Author:", "Base Level:", "Creation:" };
        static const int ROWS[] = { 89, 101, 113, 124 };
        for (int i = 0; i < 4; i++)
        {
            AddLabel(LABELS[i], 7, ROWS[i], 50, Align_Right);
            m_Values[i] = AddLabel("", 60, ROWS[i], 103);
        }
        m_Ok = AddButton("OK", 12, 137, 44, 14);
        const int cancel = AddButton("Cancel", 124, 137, 44, 14);
        SetDefaultButton(m_Ok);
        SetCancelButton(cancel);

        std::vector<std::string> names;
        for (const CustomLevels::Info& level : m_Levels)
        {
            names.push_back(level.name);
        }
        SetItems(m_List, names, 0);
        SetEnabled(m_Ok, !m_Levels.empty());
        OnChanged(m_List);
        if (m_Levels.empty())
        {
            SetText(m_Values[0], "Put .WWD files in CUSTOM");
        }
    }

private:
    virtual void OnChanged(int id) override
    {
        if (m_Levels.empty())
        {
            return;
        }
        const CustomLevels::Info& level = m_Levels[GetSelected(m_List)];
        SetText(m_Values[0], level.name);
        SetText(m_Values[1], level.author);
        SetText(m_Values[2], ToStr(level.baseLevel));
        SetText(m_Values[3], level.created);
    }

    virtual void OnPressed(int id) override
    {
        Close();
        if (id == m_Ok)
        {
            CustomLevels::Start(m_Levels[GetSelected(m_List)]);
        }
    }

    std::vector<CustomLevels::Info> m_Levels;
    int m_List;
    int m_Values[4];
    int m_Ok;
};

//=================================================================================================

namespace GameDialogs
{
    void Open(const std::string& name)
    {
        shared_ptr<Dialog> pDialog;
        if (name == "CustomLevel")
        {
            pDialog.reset(new CustomLevelDialog());
        }

        if (pDialog)
        {
            DialogStack::Get().Open(pDialog);
        }
        else
        {
            LOG_ERROR("Finestra sconosciuta: " + name);
        }
    }
}
