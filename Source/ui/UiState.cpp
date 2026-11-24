#include "ui/UiState.h"

#include "ui/Theme.h"

#include <cmath>

namespace bokehwash::ui
{

namespace
{
const juce::Identifier uiType{ "UI" };
const juce::Identifier drawerOpenId{ "drawerOpen" };
const juce::Identifier scaleId{ "scale" };
const juce::Identifier greenDisplayId{ "greenDisplay" };
} // namespace

std::optional<UiSettings> readUiSettings(const juce::XmlElement& stateXml)
{
    const auto* ui = stateXml.getChildByName(uiType);
    if (ui == nullptr)
        return std::nullopt;

    UiSettings settings;
    settings.drawerOpen = ui->getBoolAttribute(drawerOpenId, settings.drawerOpen);
    const auto scale = static_cast<float>(ui->getDoubleAttribute(scaleId, settings.scale));
    settings.greenDisplay = ui->getBoolAttribute(greenDisplayId, settings.greenDisplay);
    settings.scale = std::isfinite(scale) ? juce::jlimit(theme::minScale, theme::maxScale, scale) : 1.0f;
    return settings;
}

void removeUiSettings(juce::XmlElement& stateXml)
{
    while (auto* ui = stateXml.getChildByName(uiType))
        stateXml.removeChildElement(ui, true);
}

void writeUiSettings(juce::XmlElement& stateXml, const UiSettings& settings)
{
    removeUiSettings(stateXml);
    auto* ui = stateXml.createNewChildElement(uiType);
    ui->setAttribute(drawerOpenId, settings.drawerOpen);
    ui->setAttribute(scaleId, static_cast<double>(settings.scale));
    ui->setAttribute(greenDisplayId, settings.greenDisplay);
}

UiSettings UiSettingsStore::get() const
{
    const juce::ScopedLock scope{ lock };
    return settings;
}

void UiSettingsStore::set(const UiSettings& newSettings)
{
    const juce::ScopedLock scope{ lock };
    settings = newSettings;
}

void UiSettingsStore::restore(const UiSettings& newSettings)
{
    set(newSettings);
    sendChangeMessage();
}

} // namespace bokehwash::ui
