#pragma once
#include <QRect>
#include <QString>
#include <vector>
namespace capsnag {
enum class PresetKind { Display, Region, FixedRegion, RepeatRegion, AllDisplays, Window };
enum class PresetOutput { Preview, ExportPrompt, LibraryPrompt };
struct CapturePreset {
    QString name;
    PresetKind kind=PresetKind::Display;
    int delay=0;
    QRect region; // only FixedRegion; physical pixels, selected display each invocation
    PresetOutput output=PresetOutput::Preview;
    int functionKey=0; // disabled or F1–F11; modifier pair is platform-specific
};
constexpr int maxCapturePresets=16;
QString presetKindName(PresetKind kind);
QString presetOutputName(PresetOutput output);
QString defaultPresetPath();
std::vector<CapturePreset> defaultPresets();
bool validatePresets(const std::vector<CapturePreset>& presets,QString& error);
bool loadPresets(const QString& path,std::vector<CapturePreset>& presets,QString& error);
bool savePresets(const QString& path,const std::vector<CapturePreset>& presets,QString& error);
}
