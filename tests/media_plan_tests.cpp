#include "core/media_plan.hpp"
#include <algorithm>
#include <iostream>
#include <limits>
#include <stdexcept>
using namespace capsnag;
static void check(bool x,const char* msg){if(!x)throw std::runtime_error(msg);}
static MediaInput clip(std::string p,bool sound=true,std::int64_t ms=2000){return {std::move(p),MediaKind::IsoBmff,ms,320,180,true,sound};}
static MediaInput image(std::string p){return {std::move(p),MediaKind::Png,0,320,180,true,false};}
static MediaInput narration(std::string p){return {std::move(p),MediaKind::Wav,2000,0,0,false,true};}
static bool contains(const MediaPlan& p,const std::string& s){return std::find(p.arguments.begin(),p.arguments.end(),s)!=p.arguments.end();}
static std::string graph(const MediaPlan& p){
    auto it=std::find(p.arguments.begin(),p.arguments.end(),"-filter_complex");
    return it!=p.arguments.end()&&++it!=p.arguments.end()?*it:"";
}
int main(int argc,char** argv){
    try{
        MediaRequest r;r.width=320;r.height=180;r.fps=15;r.gifSize=320;r.gifFps=8;r.beginMs=500;r.endMs=1500;
        r.inputs={clip("/tmp/clip [a];'$x.mp4")};r.output="/tmp/result.mp4";
        MediaPlan p;std::string e;
        if(argc>1){
            // Fixed synthetic fixtures only. Emit one argument per line; the harness
            // uses subprocess argv directly, never a shell.
            check(argc>=5,"fixture invocation");std::string mode=argv[1];r.output=argv[2];
            r.inputs={clip(argv[3])};
            if(mode=="trim")r.operation=MediaOperation::Trim;
            else if(mode=="remove")r.operation=MediaOperation::Remove;
            else if(mode=="combine"){r.operation=MediaOperation::Combine;r.inputs.push_back(clip(argv[4],false,1500));}
            else if(mode=="gif")r.operation=MediaOperation::Gif;
            else if(mode=="still")r.operation=MediaOperation::Still;
            else if(mode=="noise")r.operation=MediaOperation::NoiseReduce;
            else if(mode=="slides"){check(argc==6,"slide fixtures");r.operation=MediaOperation::Slideshow;r.slideMs=1000;r.inputs={image(argv[3]),image(argv[4]),narration(argv[5])};}
            else throw std::runtime_error("unknown fixture operation");
            check(makeMediaPlan(r,p,e),e.c_str());
            for(const auto& a:p.arguments)std::cout<<a<<"\n";
            return 0;
        }
        check(isAbsoluteMediaPath("/tmp/abc [x];.mp4"),"POSIX");
        check(isAbsoluteMediaPath("C:/video with space.mp4"),"Windows");
        check(!isAbsoluteMediaPath("https://example.invalid/file"),"URL");
        check(!isAbsoluteMediaPath("//network/file"),"UNC");
        check(!isAbsoluteMediaPath("\\\\network\\file"),"UNC windows");
        check(!isAbsoluteMediaPath("C:relative.mp4"),"relative drive");
        check(!isAbsoluteMediaPath("C:/x.mp4:stream"),"ADS");
        check(!isAbsoluteMediaPath("/tmp/a\nb"),"control");
        check(makeMediaPlan(r,p,e),"trim");
        check(p.expectedDurationMs==1000&&p.audio&&contains(p,r.inputs[0].path)&&contains(p,"-protocol_whitelist")&&contains(p,"-n"),"trim metadata");
        check(graph(p).find(r.inputs[0].path)==std::string::npos&&graph(p).find("trim=start=0.500:end=1.500")!=std::string::npos,"no path in graph");
        auto invalid=r;invalid.endMs=std::numeric_limits<std::int64_t>::min();check(!makeMediaPlan(invalid,p,e),"overflow-resistant");
        invalid=r;invalid.output=invalid.inputs[0].path;check(!makeMediaPlan(invalid,p,e),"no input overwrite");
        invalid=r;invalid.inputs[0].width=99999;check(!makeMediaPlan(invalid,p,e),"dimension cap");
        invalid=r;invalid.beginMs=0;invalid.endMs=2000;invalid.operation=MediaOperation::Remove;check(!makeMediaPlan(invalid,p,e),"remove all");
        r.operation=MediaOperation::Remove;check(makeMediaPlan(r,p,e)&&p.expectedDurationMs==1000&&graph(p).find("concat=n=2:v=1:a=1")!=std::string::npos,"remove middle");
        r.operation=MediaOperation::Combine;r.inputs.push_back(clip("/tmp/clip2.mp4",false,1500));check(makeMediaPlan(r,p,e)&&p.expectedDurationMs==3500&&graph(p).find("anullsrc")!=std::string::npos,"mixed audio join");
        r.keepAudio=false;check(makeMediaPlan(r,p,e)&&!p.audio&&contains(p,"-an"),"explicit silent join");
        r.inputs.resize(1);r.keepAudio=true;r.operation=MediaOperation::Gif;check(makeMediaPlan(r,p,e)&&p.outputKind==MediaKind::Gif&&graph(p).find("paletteuse")!=std::string::npos,"GIF");
        r.operation=MediaOperation::Still;check(makeMediaPlan(r,p,e)&&p.outputKind==MediaKind::Png&&contains(p,"-frames:v"),"still");
        r.operation=MediaOperation::NoiseReduce;check(makeMediaPlan(r,p,e)&&graph(p).find("afftdn")!=std::string::npos,"noise");
        r.inputs[0].audio=false;check(!makeMediaPlan(r,p,e),"noise no audio");
        r.operation=MediaOperation::Slideshow;r.inputs={image("/tmp/a.png"),image("/tmp/b.png"),narration("/tmp/n.wav")};r.slideMs=1000;
        check(makeMediaPlan(r,p,e)&&p.expectedDurationMs==2000&&p.audio&&graph(p).find("[2:a:0]")!=std::string::npos,"narrated slides");
        r.inputs.pop_back();check(makeMediaPlan(r,p,e)&&!p.audio,"silent slides");
        std::vector<std::string> probe;check(makeProbeArguments(clip("/tmp/a.mp4"),probe,e)&&std::find(probe.begin(),probe.end(),"-enable_drefs")!=probe.end(),"forced demux/protocol");
        std::vector<std::string> caption;check(makeCaptionAudioArguments(clip("/tmp/clip [x];.mp4"),"/tmp/caption.wav",caption,e)&&
            std::find(caption.begin(),caption.end(),"pcm_s16le")!=caption.end()&&std::find(caption.begin(),caption.end(),"-enable_drefs")!=caption.end()&&
            std::find(caption.begin(),caption.end(),"-protocol_whitelist")!=caption.end(),"caption audio local normalized plan");
        check(!makeCaptionAudioArguments(clip("/tmp/noaudio.mp4",false),"/tmp/a.wav",caption,e)&&
            !makeCaptionAudioArguments(clip("/tmp/long.mp4",true,maxCaptionDurationMs+1),"/tmp/a.wav",caption,e)&&
            !makeCaptionAudioArguments(clip("/tmp/a.mp4"),"/tmp/a.mp4",caption,e),"caption invalid inputs");
        std::cout<<"PASS: bounded media paths, ranges, settings, local-only argv, all seven operation plans\n";
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}
}
