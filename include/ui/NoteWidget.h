#ifndef NOTECONTROL_H
#define NOTECONTROL_H

#include <string>
#include <functional>

class SettingsManager;

// NoteControl - 便签控件（由 MainWindow 管理）
class NoteControl
{
public:
    NoteControl(SettingsManager* settings);
    ~NoteControl();

    void setDate(int year, int month, int day);
    bool isDate(int year, int month, int day) const {
        return year == m_year && month == m_month && day == m_day;
    }
    void loadNote();
    bool saveNote(const std::wstring& text);

    std::wstring getNoteText() const;

private:
    SettingsManager* m_settings = nullptr;
    int m_year = 0;
    int m_month = 0;
    int m_day = 0;
    std::wstring m_noteText;
};

#endif // NOTECONTROL_H
