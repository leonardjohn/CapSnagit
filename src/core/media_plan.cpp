#include "core/media_plan.hpp"
#include <algorithm>
#include <cctype>
#include <utility>

namespace capsnag {
namespace {
using Args=std::vector<std::string>;
void add(Args& a,std::initializer_list<std::string> b){a.insert(a.end(),b.begin(),b.end());}
std::string seconds(std::int64_t ms){
    auto fraction=std::to_string(ms%1000);fraction.insert(0,3-fraction.size(),'0');
    return std::to_string(ms/1000)+"."+fraction;
}
const char* demuxer(MediaKind k){
    switch(k){
        case MediaKind::IsoBmff:return "mov";
        case MediaKind::Matroska:return "matroska";
        case MediaKind::Wav:return "wav";
        case MediaKind::Mp3:return "mp3";
        case MediaKind::Flac:return "flac";
        case MediaKind::Ogg:return "ogg";
        case MediaKind::Png:return "image2";
        case MediaKind::Gif:return "gif";
    }return nullptr;
}
bool clipKind(MediaKind k){return k==MediaKind::IsoBmff||k==MediaKind::Matroska;}
bool audioKind(MediaKind k){return clipKind(k)||k==MediaKind::Wav||k==MediaKind::Mp3||k==MediaKind::Flac||k==MediaKind::Ogg;}
bool durationOK(std::int64_t d){return d>=100&&d<=maxMediaDurationMs;}
bool dimsOK(int w,int h){return w>0&&h>0&&w<=8192&&h<=8192&&std::int64_t(w)*h<=33554432;}
bool validClip(const MediaInput& i){return clipKind(i.kind)&&isAbsoluteMediaPath(i.path)&&i.video&&durationOK(i.durationMs)&&dimsOK(i.width,i.height);}
bool validImage(const MediaInput& i){return i.kind==MediaKind::Png&&isAbsoluteMediaPath(i.path)&&i.video&&!i.audio&&dimsOK(i.width,i.height);}
bool validAudio(const MediaInput& i){return audioKind(i.kind)&&isAbsoluteMediaPath(i.path)&&i.audio&&!i.video&&durationOK(i.durationMs);}
void inputArgs(Args& a,const MediaInput& in,std::int64_t imageDuration=0,int fps=30){
    add(a,{"-protocol_whitelist","file","-probesize","16777216","-analyzeduration","10000000","-f",demuxer(in.kind)});
    if(in.kind==MediaKind::IsoBmff)add(a,{"-enable_drefs","0","-use_absolute_path","0"});
    if(in.kind==MediaKind::Png){
        add(a,{"-pattern_type","none"});
        if(imageDuration>0)add(a,{"-loop","1","-framerate",std::to_string(fps),"-t",seconds(imageDuration)});
    }
    add(a,{"-i",in.path});
}
std::string normalizedVideo(int w,int h,int fps){
    auto ws=std::to_string(w),hs=std::to_string(h);
    return "scale="+ws+":"+hs+":force_original_aspect_ratio=decrease:force_divisible_by=2,pad="+ws+":"+hs+
           ":(ow-iw)/2:(oh-ih)/2:color=black,setsar=1,fps="+std::to_string(fps)+",format=yuv420p";
}
std::string indexLabel(std::size_t i,const char* type){return "["+std::to_string(i)+":"+type+":0]";}
std::string label(const char* prefix,std::size_t i){return "["+std::string(prefix)+std::to_string(i)+"]";}
struct Segment{std::size_t index;std::int64_t start,end;};
}
bool isAbsoluteMediaPath(const std::string& p){
    if(p.empty()||p.size()>32768||std::any_of(p.begin(),p.end(),[](unsigned char c){return c<32||c==127;}))return false;
    // Disallow UNC, device paths and URLs. OS-visible mounted/synced local directories
    // remain outside the application's provenance control.
    if(p[0]=='/')return p.size()>1&&p[1]!='/'&&p[1]!='\\';
    return p.size()>3&&((p[0]>='A'&&p[0]<='Z')||(p[0]>='a'&&p[0]<='z'))&&p[1]==':'&&(p[2]=='/'||p[2]=='\\')
        &&p[3]!='/'&&p[3]!='\\'&&p.find(':',2)==std::string::npos;
}
bool makeProbeArguments(const MediaInput& input,Args& args,std::string& error){
    args.clear();error.clear();
    if(!isAbsoluteMediaPath(input.path)||!demuxer(input.kind)){
        error="Unsupported local media path or container.";return false;
    }
    args={"-v","error","-max_alloc","134217728"};
    inputArgs(args,input);
    add(args,{"-show_entries","format=duration:stream=index,codec_type,codec_name,width,height,sample_rate,channels:stream_disposition=attached_pic","-of","json"});
    return true;
}
bool makeCaptionAudioArguments(const MediaInput& input,const std::string& output,Args& args,std::string& error){
    args.clear();error.clear();
    if(!audioKind(input.kind)||!input.audio||input.durationMs<100||input.durationMs>maxCaptionDurationMs||
       !isAbsoluteMediaPath(input.path)||!isAbsoluteMediaPath(output)||output==input.path){
        error="Choose one local media input with audio, no longer than 30 minutes, and a separate WAV path.";return false;
    }
    args={"-hide_banner","-nostdin","-v","error","-n","-max_alloc","134217728","-threads","2","-filter_threads","2","-copyts","-start_at_zero"};
    inputArgs(args,input);
    add(args,{"-map","0:a:0","-vn","-sn","-dn","-map_metadata","-1","-map_chapters","-1",
        "-af","aresample=async=1:first_pts=0","-ac","1","-ar","16000","-c:a","pcm_s16le","-t",seconds(input.durationMs),"-f","wav",output});
    return true;
}
bool makeMediaPlan(const MediaRequest& r,MediaPlan& plan,std::string& error){
    plan={};error.clear();
    auto fail=[&](const char* e){error=e;return false;};
    if(r.inputs.empty()||r.inputs.size()>maxMediaInputs||!isAbsoluteMediaPath(r.output))return fail("Choose bounded local media inputs and a new output file.");
    if(r.width<160||r.height<90||r.width>1920||r.height>1080||r.width%2||r.height%2||
       (r.fps!=15&&r.fps!=24&&r.fps!=30)||r.gifSize<160||r.gifSize>640||r.gifFps<5||r.gifFps>15)
        return fail("Unsupported output settings.");
    for(const auto& i:r.inputs)if(i.path==r.output)return fail("Input and output must be different files.");
    const bool slideshow=r.operation==MediaOperation::Slideshow;
    if(!slideshow&&r.operation!=MediaOperation::Combine&&r.inputs.size()!=1)return fail("This operation requires exactly one clip.");
    if(r.operation==MediaOperation::Combine&&r.inputs.size()<2)return fail("Choose at least two clips.");
    Args a={"-hide_banner","-nostdin","-v","error","-n","-max_alloc","134217728","-filter_threads","2","-filter_complex_threads","2"};
    std::vector<Segment> segments;
    std::int64_t total=0;
    bool includeAudio=false;
    std::size_t narrationIndex=r.inputs.size();
    if(slideshow){
        if(r.slideMs<500||r.slideMs>60000)return fail("Slide duration must be 0.5–60 seconds.");
        if(validAudio(r.inputs.back()))narrationIndex=r.inputs.size()-1;
        const auto slides=narrationIndex;
        if(slides==0)return fail("Choose at least one still image before narration.");
        for(std::size_t i=0;i<slides;++i){
            if(!validImage(r.inputs[i]))return fail("Slideshow requires validated private PNG stills.");
            inputArgs(a,r.inputs[i],r.slideMs,r.fps);
            segments.push_back({i,0,r.slideMs});total+=r.slideMs;
        }
        if(narrationIndex<r.inputs.size()){
            if(!r.keepAudio)return fail("Enable audio to use selected narration.");
            inputArgs(a,r.inputs[narrationIndex]);includeAudio=true;
        }
    }else{
        for(const auto& i:r.inputs){if(!validClip(i))return fail("Clip has unsupported dimensions, duration or container.");inputArgs(a,i);}
        const auto duration=r.inputs.front().durationMs;
        if(r.operation==MediaOperation::Still){
            if(r.beginMs<0||r.beginMs>=duration)return fail("Frame timestamp must be inside the clip.");
            // Accurate input seeking before demux, followed by a decoded frame.
            a={"-hide_banner","-nostdin","-v","error","-n","-max_alloc","134217728","-threads","2","-ss",seconds(r.beginMs)};
            inputArgs(a,r.inputs.front());
            add(a,{"-map","0:v:0","-map_metadata","-1","-map_chapters","-1","-an","-frames:v","1","-c:v","png","-f","image2","-update","1",r.output});
            plan={std::move(a),0,false,MediaKind::Png};return true;
        }
        if(r.operation==MediaOperation::Trim||r.operation==MediaOperation::Remove||r.operation==MediaOperation::Gif){
            if(r.beginMs<0||r.endMs>duration||r.endMs<=r.beginMs||r.endMs-r.beginMs<100)return fail("Select a valid range of at least 0.1 seconds.");
            if(r.operation==MediaOperation::Remove){
                if(r.beginMs>=100)segments.push_back({0,0,r.beginMs});
                else if(r.beginMs!=0)return fail("Remaining beginning must be at least 0.1 seconds.");
                if(duration-r.endMs>=100)segments.push_back({0,r.endMs,duration});
                else if(r.endMs!=duration)return fail("Remaining ending must be at least 0.1 seconds.");
                if(segments.empty())return fail("Removal would leave no media.");
            }else segments.push_back({0,r.beginMs,r.endMs});
        }else if(r.operation==MediaOperation::Combine||r.operation==MediaOperation::NoiseReduce){
            for(std::size_t i=0;i<r.inputs.size();++i)segments.push_back({i,0,r.inputs[i].durationMs});
        }else return fail("Unknown media operation.");
        for(const auto& s:segments)total+=s.end-s.start;
        includeAudio=r.keepAudio&&std::any_of(r.inputs.begin(),r.inputs.end(),[](const auto& i){return i.audio;});
        if(r.operation==MediaOperation::NoiseReduce&&!includeAudio)return fail("Noise reduction requires an audio track.");
    }
    if(!durationOK(total))return fail("Output duration exceeds the one-hour limit or is empty.");
    if(r.operation==MediaOperation::Gif){
        if(total>30000)return fail("GIF export is limited to 30 seconds.");
        auto size=std::to_string(r.gifSize),fps=std::to_string(r.gifFps);
        std::string filter="[0:v:0]setpts=PTS-STARTPTS,trim=start="+seconds(r.beginMs)+":end="+seconds(r.endMs)+
            ",setpts=PTS-STARTPTS,fps="+fps+",scale="+size+":"+size+":force_original_aspect_ratio=decrease:flags=lanczos,setsar=1,split[g1][g2];"
            "[g1]palettegen=stats_mode=diff:reserve_transparent=0[p];[g2][p]paletteuse=dither=sierra2_4a[g]";
        add(a,{"-filter_complex",filter,"-map","[g]","-map_metadata","-1","-map_chapters","-1","-an","-loop","0","-fs",std::to_string(maxMediaOutputBytes),"-f","gif",r.output});
        plan={std::move(a),total,false,MediaKind::Gif};return true;
    }
    std::string graph;
    const bool perSegmentAudio=includeAudio&&!slideshow;
    for(std::size_t j=0;j<segments.size();++j){
        const auto s=segments[j];const auto length=seconds(s.end-s.start);
        graph+=indexLabel(s.index,"v")+"setpts=PTS-STARTPTS,trim=start="+seconds(s.start)+":end="+seconds(s.end)+
           ",setpts=PTS-STARTPTS,"+normalizedVideo(r.width,r.height,r.fps)+",tpad=stop_mode=clone:stop_duration="+length+
           ",trim=duration="+length+",setpts=PTS-STARTPTS"+label("v",j)+";";
        if(perSegmentAudio){
            if(r.inputs[s.index].audio){
                graph+=indexLabel(s.index,"a")+"asetpts=PTS-STARTPTS,atrim=start="+seconds(s.start)+":end="+seconds(s.end)+
                       ",asetpts=PTS-STARTPTS,aresample=48000,aformat=sample_fmts=fltp:channel_layouts=stereo";
                if(r.operation==MediaOperation::NoiseReduce)graph+=",afftdn=nf=-25";
                graph+=",apad,atrim=duration="+length+",asetpts=PTS-STARTPTS"+label("a",j)+";";
            }else graph+="anullsrc=r=48000:cl=stereo,atrim=duration="+length+",aformat=sample_fmts=fltp"+label("a",j)+";";
        }
    }
    for(std::size_t j=0;j<segments.size();++j){
        graph+=label("v",j);if(perSegmentAudio)graph+=label("a",j);
    }
    graph+="concat=n="+std::to_string(segments.size())+":v=1:a="+(perSegmentAudio?"1":"0")+"[v]";
    if(perSegmentAudio)graph+="[a]";
    if(slideshow&&includeAudio)graph+=";"+indexLabel(narrationIndex,"a")+"asetpts=PTS-STARTPTS,aresample=48000,aformat=sample_fmts=fltp:channel_layouts=stereo,apad,atrim=duration="+seconds(total)+"[a]";
    add(a,{"-filter_complex",graph,"-map","[v]"});
    if(includeAudio)add(a,{"-map","[a]","-c:a","aac","-b:a","128k","-ar","48000","-ac","2"});
    else add(a,{"-an"});
    add(a,{"-map_metadata","-1","-map_chapters","-1","-sn","-dn","-c:v","libx264","-preset","veryfast","-crf","23",
        "-pix_fmt","yuv420p","-threads","2","-movflags","+faststart","-t",seconds(total),"-fs",std::to_string(maxMediaOutputBytes),"-f","mp4",r.output});
    plan={std::move(a),total,includeAudio,MediaKind::IsoBmff};return true;
}
}
