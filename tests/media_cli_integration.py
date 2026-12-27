"""Exercise the actual portable planner against trusted local FFmpeg, synthetic fixtures only."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import sys

def run(args, text=False):
    return subprocess.run([str(x) for x in args], check=True, capture_output=True,
                          text=text, timeout=90).stdout

def main():
    p=argparse.ArgumentParser()
    p.add_argument("planner", type=Path)
    p.add_argument("--require", action="store_true")
    ns=p.parse_args()
    ff=shutil.which("ffmpeg")
    fp=shutil.which("ffprobe")
    if not ff or not fp:
        print("SKIP: separately installed FFmpeg/FFprobe unavailable")
        return 1 if ns.require else 77
    enc=run([ff,"-hide_banner","-encoders"],True)
    if not all(x in enc for x in ("libx264"," aac "," gif "," png ")):
        print("SKIP: required fixture/operation encoders unavailable")
        return 1 if ns.require else 77
    with tempfile.TemporaryDirectory(prefix="capsnag-media-") as tmp:
        root=Path(tmp).resolve()
        a=root/"a [fixture] ;'clip.mp4"; b=root/"b clip.mp4"
        im1=root/"red.png";im2=root/"blue.png";audio=root/"narration.wav"
        base=[ff,"-nostdin","-v","error","-n","-filter_threads","2","-threads","2"]
        run(base+["-f","lavfi","-i","color=red:s=320x180:r=15:d=2","-f","lavfi","-i","sine=frequency=440:sample_rate=48000:duration=2","-c:v","libx264","-pix_fmt","yuv420p","-c:a","aac",a])
        run(base+["-f","lavfi","-i","color=blue:s=320x180:r=15:d=1.5","-an","-c:v","libx264","-pix_fmt","yuv420p",b])
        for color, dest in [("red",im1),("blue",im2)]:
            run(base+["-f","lavfi","-i",f"color={color}:s=320x180","-frames:v","1","-threads","1","-update","1",dest])
        run(base+["-f","lavfi","-i","sine=frequency=600:sample_rate=48000:duration=2","-c:a","pcm_s16le",audio])
        sources=[a,b,im1,im2,audio]
        hashes=[hashlib.sha256(x.read_bytes()).hexdigest() for x in sources]
        cases=[("trim","mp4",1,True),("remove","mp4",1,True),
               ("combine","mp4",3.5,True),("gif","gif",1,False),
               ("still","png",0,False),("noise","mp4",2,True),("slides","mp4",2,True)]
        for mode, ext, dur, has_audio in cases:
            out=root/f"{mode}.{ext}"
            inputs=[im1,im2,audio] if mode=="slides" else [a,b]
            argv=run([ns.planner.resolve(),mode,out,*inputs],True).splitlines()
            run([ff,*argv])
            assert out.stat().st_size>128
            result=json.loads(run([fp,"-v","error","-show_streams","-show_format","-of","json",out],True))
            streams=result["streams"]
            video=[s for s in streams if s["codec_type"]=="video"]
            assert len(video)==1 and bool([s for s in streams if s["codec_type"]=="audio"])==has_audio,(mode,streams)
            assert video[0]["codec_name"]=={"mp4":"h264","gif":"gif","png":"png"}[ext]
            if dur:
                actual=float(result["format"]["duration"])
                assert abs(actual-dur)<=0.25,(mode,actual,dur)
            else:
                rgb=run([ff,"-v","error","-i",out,"-frames:v","1","-f","rawvideo","-pix_fmt","rgb24","-threads","1","-"])
                assert len(rgb)==320*180*3 and rgb[0]>200 and rgb[1]<40 and rgb[2]<40
            before=hashlib.sha256(out.read_bytes()).digest()
            duplicate=subprocess.run([ff,*argv],capture_output=True,timeout=30)
            assert hashlib.sha256(out.read_bytes()).digest()==before,(mode,duplicate.returncode)
            print(f"PASS: {mode}, expected streams/duration or pixel color, no overwrite")
        assert hashes==[hashlib.sha256(x.read_bytes()).hexdigest() for x in sources]
        print("PASS: all source bytes preserved")
    return 0
if __name__=="__main__":
    try:
        sys.exit(main())
    except subprocess.CalledProcessError as exc:
        print("FAIL: synthetic CLI process",exc.returncode,exc.stderr)
        sys.exit(1)
