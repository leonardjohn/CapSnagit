#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace capsnag {
enum class MediaKind { IsoBmff, Matroska, Wav, Mp3, Flac, Ogg, Png, Gif };
enum class MediaOperation { Trim, Remove, Combine, Gif, Still, NoiseReduce, Slideshow };
constexpr std::int64_t maxMediaDurationMs=3600000;
constexpr std::int64_t maxCaptionDurationMs=1800000;
constexpr std::int64_t maxMediaOutputBytes=1024LL*1024*1024;
constexpr std::size_t maxMediaInputs=12;
struct MediaInput {
    std::string path; // UTF-8 absolute path, passed as one argument, never interpolated in a filter.
    MediaKind kind=MediaKind::IsoBmff;
    std::int64_t durationMs=0;
    int width=0,height=0;
    bool video=false,audio=false;
};
struct MediaRequest {
    MediaOperation operation=MediaOperation::Trim;
    std::vector<MediaInput> inputs;
    std::string output;
    std::int64_t beginMs=0,endMs=0,slideMs=3000;
    int width=1280,height=720,fps=30,gifSize=480,gifFps=12;
    bool keepAudio=true;
};
struct MediaPlan {
    std::vector<std::string> arguments;
    std::int64_t expectedDurationMs=0;
    bool audio=false;
    MediaKind outputKind=MediaKind::IsoBmff;
};
bool isAbsoluteMediaPath(const std::string& path);
bool makeProbeArguments(const MediaInput& input,std::vector<std::string>& args,std::string& error);
bool makeCaptionAudioArguments(const MediaInput& input,const std::string& output,std::vector<std::string>& args,std::string& error);
bool makeMediaPlan(const MediaRequest& request,MediaPlan& plan,std::string& error);
}
