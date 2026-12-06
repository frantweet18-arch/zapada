#include "InstrumentPicker.h"
#include "engine/Text.h"

namespace zapada
{
void InstrumentPicker::Model::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool isSelected)
{
    if (row < 0 || row >= count())
        return;

    if (isSelected)
    {
        g.setColour (juce::Colour (0xff3b82f6).withAlpha (0.85f));
        g.fillRoundedRectangle (3.0f, 1.0f, (float) w - 6.0f, (float) h - 2.0f, 5.0f);
    }

    g.setColour (juce::Colours::white.withAlpha (isSelected ? 1.0f : 0.85f));
    g.setFont (juce::FontOptions (15.0f));
    g.drawText (text (row), 12, 0, w - 16, h, juce::Justification::centredLeft, true);
}

InstrumentPicker::InstrumentPicker (const BuiltInInstruments& lib, juce::String current, juce::String onlyCategory)
    : library (lib), currentId (std::move (current)), categories (lib.getCategories())
{
    if (onlyCategory.isNotEmpty())
        categories = { onlyCategory };

    categoryModel.count    = [this] { return (int) categories.size() + (categories.size() > 1 ? 1 : 0); };   // +1 = "Todos" al final
    categoryModel.text     = [this] (int r) { return r < (int) categories.size() ? categories[(size_t) r] : juce::String ("Todos"); };
    categoryModel.selected = [this] (int) { refreshInstruments(); };

    instrumentModel.count    = [this] { return (int) shown.size(); };
    instrumentModel.text     = [this] (int r) { return shown[(size_t) r]->label; };
    instrumentModel.selected = [this] (int r) { pickRow (r); };

    for (auto* l : { &categoryList, &instrumentList })
    {
        l->setRowHeight (30);
        l->setColour (juce::ListBox::backgroundColourId, juce::Colour (0xff1b1e25));
        l->setColour (juce::ListBox::outlineColourId, juce::Colour (0xff2c303a));
        l->setOutlineThickness (1);
        addAndMakeVisible (l);
    }

    categoryList.setModel (&categoryModel);
    instrumentList.setModel (&instrumentModel);

    search.setTextToShowWhenEmpty (u8"Buscar instrumento…"_s, juce::Colours::grey);
    search.onTextChange = [this] { refreshInstruments(); };
    addAndMakeVisible (search);

    hint.setColour (juce::Label::textColourId, juce::Colours::grey);
    hint.setFont (juce::FontOptions (13.0f));
    addAndMakeVisible (hint);

    done.onClick = [this] { if (onDone) onDone(); };
    addAndMakeVisible (done);

    // arrancar parado en la categoría del instrumento actual
    int startRow = 0;

    if (auto* info = library.find (currentId))
        for (size_t i = 0; i < categories.size(); ++i)
            if (categories[i] == info->category && info->category != "Favoritos")
                startRow = (int) i;

    categoryList.selectRow (startRow);
    categoryList.scrollToEnsureRowIsOnscreen (startRow);
    refreshInstruments();
    setSize (640, 460);
}

void InstrumentPicker::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto bottom = r.removeFromBottom (36);
    done.setBounds (bottom.removeFromRight (110));
    hint.setBounds (bottom);
    r.removeFromBottom (8);
    search.setBounds (r.removeFromTop (30));
    r.removeFromTop (8);
    categoryList.setBounds (r.removeFromLeft (190));
    r.removeFromLeft (8);
    instrumentList.setBounds (r);
}

void InstrumentPicker::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff15171c));
}

void InstrumentPicker::refreshInstruments()
{
    shown.clear();

    const int catRow = categoryList.getSelectedRow();
    const bool all = catRow < 0 || catRow >= (int) categories.size();
    const auto query = search.getText().trim();

    for (auto& i : library.getAll())
    {
        if (query.isNotEmpty())
        {
            if (! i.label.containsIgnoreCase (query) && ! i.category.containsIgnoreCase (query))
                continue;
        }
        else if (! all && i.category != categories[(size_t) catRow])
        {
            continue;
        }

        shown.push_back (&i);
    }

    const juce::ScopedValueSetter<bool> guard (refreshing, true);
    instrumentList.updateContent();
    instrumentList.deselectAllRows();

    for (size_t i = 0; i < shown.size(); ++i)
        if (shown[i]->id == currentId)
            instrumentList.selectRow ((int) i, true, true);   // marca el actual (el guard evita recargarlo)

    instrumentList.repaint();
}

void InstrumentPicker::pickRow (int row)
{
    if (refreshing || row < 0 || row >= (int) shown.size())
        return;

    currentId = shown[(size_t) row]->id;

    if (onPick)
        onPick (currentId);
}

void InstrumentPicker::show (const juce::String& title, const BuiltInInstruments& lib, const juce::String& currentId,
                             std::function<void (const juce::String&)> onPick, const juce::String& onlyCategory)
{
    auto* picker = new InstrumentPicker (lib, currentId, onlyCategory);
    picker->onPick = std::move (onPick);

    juce::DialogWindow::LaunchOptions o;
    o.dialogTitle = title;
    o.dialogBackgroundColour = juce::Colour (0xff15171c);
    o.content.setOwned (picker);
    o.componentToCentreAround = nullptr;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;

    auto* dialog = o.launchAsync();
    picker->onDone = [dialog] { if (dialog != nullptr) dialog->exitModalState (0); };
}
} // namespace zapada
