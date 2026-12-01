#include "Common.h"
#include "BaseMainFrame.h"
#include "CustomTextControls.h"
#include "LinkedControl.h"

const wxString BATCHWARNING = "Use b+[x], b-[x], b*[x] or b/[x]\nwhere [x] is a number.";
const wxString BWTITLE = "Incorrect batch script!";
const wxString IETITLE = "Invalid entry!";
unsigned AGETextCtrl::SMALL = 50;
unsigned AGETextCtrl::MEDIUM = 70;
unsigned AGETextCtrl::NORMAL = 100;
unsigned AGETextCtrl::LARGE = 150;
unsigned AGETextCtrl::GIANT = 200;
wxColour AGETextCtrl::ByteColor(255, 235, 215);
wxColour AGETextCtrl::ShortColor(210, 230, 255);
wxColour AGETextCtrl::LongColor(215, 255, 255);
wxColour AGETextCtrl::FloatColor(255, 225, 255);

AGETextCtrl::AGETextCtrl(wxWindow *parent, int width) :
    wxTextCtrl(parent, wxID_ANY, "", wxDefaultPosition, wxSize(width, -1), wxTE_PROCESS_ENTER),
    numEdits(0), LinkedBox(nullptr)
{
}

void AGETextCtrl::SetAsText(unsigned value)
{
    ChangeValue(std::to_string(value));
}

void AGETextCtrl::update()
{
    if (container.empty())
    {
        Clear();
        Enable(false);
        if (LinkedBox != nullptr)
        {
            LinkedBox->SetChoice(-1);
            LinkedBox->EnableControl(false);
        }
        return;
    }
    editedFileId = frame->popUp.loadedFileId;
    Replenish();
    Enable(true);
}

void AGETextCtrl::refill()
{
    if (container.empty())
    {
        Clear();
        return;
    }
    editedFileId = frame->popUp.loadedFileId;
    Replenish();
}

void AGETextCtrl::HandleResults(int casted)
{
    if (LinkedBox != nullptr)
    {
        LinkedBox->SetChoice(casted);
    }
    frame->SetStatusText(wxString::Format("Edits: %zu + %zu", frame->popUp.unSaved, numEdits), 3);
    frame->popUp.unSaved += numEdits;
    numEdits = 0;
}

TextIndexControl::TextIndexControl(wxWindow *parent, wxSize dimensions) :
    wxTextCtrl(parent, wxID_ANY, "", wxDefaultPosition, dimensions, wxTE_MULTILINE),
    index(0)
{
    Bind(wxEVT_MOUSEWHEEL, [this](wxMouseEvent &event)
    {
        GetParent()->GetEventHandler()->ProcessEvent(event);
    });
}

NumberControl::NumberControl(ContainerType type, wxWindow *parent, BaseMainFrame *frame,
    std::vector<AGETextCtrl *> *group, bool connect, int width) :
    AGETextCtrl(parent, width)
{
    this->frame = frame;
    SetCastType(type);
    if (connect)
    {
        Bind(wxEVT_KILL_FOCUS, &NumberControl::OnKillFocus, this);
        Bind(wxEVT_TEXT_ENTER, &NumberControl::OnEnter, this);
    }
    if (nullptr != group)
    {
        group->push_back(this);
    }
}

void NumberControl::SetCastType(const ContainerType type)
{
    switch (type)
    {
        case CUByte:
            ShowNumber = &NumberControl::ShowNumberAs<uint8_t>;
            SaveChanges = &NumberControl::SaveChangesAs<uint8_t>;
            SetBackgroundColour(ByteColor);
            break;
        case CFloat:
            ShowNumber = &NumberControl::ShowNumberAsFloat;
            SaveChanges = &NumberControl::SaveChangesAs<float>;
            SetBackgroundColour(FloatColor);
            break;
        case CLong:
            ShowNumber = &NumberControl::ShowNumberAs<int32_t>;
            SaveChanges = &NumberControl::SaveChangesAs<int32_t>;
            SetBackgroundColour(LongColor);
            break;
        case CULong:
            ShowNumber = &NumberControl::ShowNumberAs<uint32_t>;
            SaveChanges = &NumberControl::SaveChangesAs<uint32_t>;
            SetBackgroundColour(LongColor);
            break;
        case CShort:
            ShowNumber = &NumberControl::ShowNumberAs<int16_t>;
            SaveChanges = &NumberControl::SaveChangesAs<int16_t>;
            SetBackgroundColour(ShortColor);
            break;
    }
}

template <typename T>
int NumberControl::SaveChangesAs(bool force)
{
    if (frame->popUp.hexMode || container.empty())
    {
        return 1;
    }

    if (editedFileId != frame->popUp.loadedFileId)
    {
        return 1;
    }

    std::string text = GetValue().ToStdString();
    if (text.empty())
    {
        T value;
        std::memcpy(&value, container.back(), sizeof(T));
        ChangeValue(std::format("{}", value));
        return 1;
    }

    short batchMode = 0;
    if (text[0] == 'b')
    {
        if (text.size() < 3)
        {
            frame->popUp.post(BATCHWARNING, BWTITLE, this);
            return 2;
        }

        switch ((char)text[1])
        {
            case '+':
                batchMode = 1;
                text = text.substr(2);
                break;
            case '-':
                batchMode = 2;
                text = text.substr(2);
                break;
            case '*':
                batchMode = 3;
                text = text.substr(2);
                break;
            case '/':
                batchMode = 4;
                text = text.substr(2);
                break;
            case '%':
                if constexpr (std::is_integral_v<T>)
                {
                    batchMode = 5;
                    text = text.substr(2);
                    break;
                }
            default:
                frame->popUp.post(BATCHWARNING, BWTITLE, this);
                return 2;
        }
    }

    T casted, value;
    if (text == "max")
    {
        casted = std::numeric_limits<T>::max();
    }
    else if (text == "min")
    {
        casted = std::numeric_limits<T>::min();
    }
    else if (!TryParse(text, casted))
    {
        frame->popUp.post(std::format("Please enter a number from {} to {}", std::numeric_limits<T>::min(), std::numeric_limits<T>::max()), IETITLE, this);
        return 2;
    }

    if (batchMode > 0)
    {
        for (void *pointer : container)
        {
            std::memcpy(&value, pointer, sizeof(T));
            switch (batchMode)
            {
                case 1:
                    value += casted;
                    break;
                case 2:
                    value -= casted;
                    break;
                case 3:
                    value *= casted;
                    break;
                case 4:
                    value /= casted;
                    break;
                case 5:
                    if constexpr (std::is_integral_v<T>)
                    {
                        value %= casted;
                        break;
                    }
            }
            std::memcpy(pointer, &value, sizeof(T));
        }
        numEdits += container.size();
        ChangeValue(std::format("{}", value));
        HandleResults(value);
        return 0;
    }

    std::memcpy(&value, container.back(), sizeof(T));
    if (value != casted || force)
    {
        for (void *pointer : container)
        {
            std::memcpy(pointer, &casted, sizeof(T));
        }
        numEdits += container.size();
        HandleResults(casted);
        return 0;
    }

    return 1;
}

template <typename T>
void NumberControl::ShowNumberAs()
{
    T value;
    std::memcpy(&value, container.back(), sizeof(T));

    if (frame->popUp.hexMode)
    {
        ChangeValue(std::format("{:0{}X}", std::bit_cast<std::make_unsigned_t<T>>(value), sizeof(T) * 2));
    }
    else
    {
        ChangeValue(std::format("{}", value));
    }

    if (LinkedBox != nullptr)
    {
        LinkedBox->SetChoice(value);
        LinkedBox->EnableControl(true);
    }
}

void NumberControl::ShowNumberAsFloat()
{
    float value;
    std::memcpy(&value, container.back(), sizeof(float));

    if (frame->popUp.hexMode)
    {
        ChangeValue(std::format("{:08X}", std::bit_cast<uint32_t>(value)));
    }
    else
    {
        if (frame->popUp.accurateFloats)
        {
            ChangeValue(std::format("{:.8g}", value));
        }
        else
        {
            if (value == std::numeric_limits<float>::max())
            {
                ChangeValue("max");
            }
            else if (value == std::numeric_limits<float>::min())
            {
                ChangeValue("min");
            }
            else
            {
                ChangeValue(std::format("{}", value));
            }
        }
    }

    if (LinkedBox != nullptr)
    {
        LinkedBox->SetChoice(value);
        LinkedBox->EnableControl(true);
    }
}

StringControl::StringControl(wxWindow *parent, BaseMainFrame *frame, std::vector<AGETextCtrl *> *group,
    unsigned length, bool connect) :
    AGETextCtrl(parent, AGETextCtrl::GIANT), maxSize(length)
{
    this->frame = frame;
    SetBackgroundColour(wxColour(220, 255, 220));
    if (connect)
    {
        Bind(wxEVT_KILL_FOCUS, &StringControl::OnKillFocus, this);
        Bind(wxEVT_TEXT_ENTER, &StringControl::OnEnter, this);
    }
    if (nullptr != group)
    {
        group->push_back(this);
    }
}

int StringControl::SaveEdits(bool forced) // This may crash the program.
{
    if (container.empty())
    {
        return 1;
    }

    if (editedFileId != frame->popUp.loadedFileId)
    {
        return 1;
    }

    std::string text = GetValue().ToStdString();
    if (*static_cast<std::string *>(container.back()) == text && !forced) // Has been changed
    {
        return 1;
    }

    if (text.length() >= 1 && (char)text[0] == '/')
    {
        char mode = text.length() >= 3 ? (char)text[1] : 0;
        switch (mode)
        {
            case '+':
            {
                for (void *pointer : container)
                {
                    std::string *str = static_cast<std::string *>(pointer);
                    *str += text.substr(2, maxSize - str->length());
                }
                numEdits += container.size();
                break;
            }
            case '-':
            {
                int cut = 0;
                if (!TryParse(text.substr(2), cut))
                {
                    frame->popUp.post(std::format("Please enter a number from 0 to {}", maxSize), BWTITLE, this);
                    return 2;
                }

                for (void *pointer : container)
                {
                    std::string *str = static_cast<std::string *>(pointer);
                    *str = str->substr(0, str->length() - cut);
                }
                numEdits += container.size();
                break;
            }
            default:
            {
                frame->popUp.post("Supported batch modifiers for strings are /+[text] and /-[integer]", BWTITLE, this);
                return 2;
            }
        }
        Replenish();
        HandleResults(0);
        return 0;
    }

    if (text.size() <= maxSize)
    {
        for (void *pointer : container)
        {
            *static_cast<std::string *>(pointer) = text;
        }
    }
    else
    {
        text = text.substr(0, maxSize);
        for (void *pointer : container)
        {
            *static_cast<std::string *>(pointer) = text;
        }
        Replenish();
    }
    numEdits += container.size();
    HandleResults(0);
    return 0;
}

void StringControl::Replenish()
{
    ChangeValue(*static_cast<std::string *>(container.back()));
}
