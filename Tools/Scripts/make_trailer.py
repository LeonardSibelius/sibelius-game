"""Cut the wrestling trailer from lab recordings (Walt, 2026-12-05: "make the wrestling video ...
featuring all the best wrestling moves especially the strength test with the new finger placement").

The recordings are lab runs at a fixed 30 frames a second in 1920x1080:
    wrestle_lab.ps1 -Tag rec_x -Every 0.03 -Res 1920x1080 -Extra "-benchmark -fps=30 ..."
Cards and captions are PNGs in Saved/Trailer/parts. Each segment is encoded on its own with a short
fade from and to black, then they are joined; a silent stereo track is added so players and
storefronts that expect audio accept the file.

    python Tools/Scripts/make_trailer.py <out.mp4> <segment spec json>
"""
import json
import os
import subprocess
import sys

FFMPEG = "ffmpeg"
FPS = 30
FADE = 9  # frames


def run(args):
    subprocess.run([FFMPEG, "-hide_banner", "-loglevel", "error", "-y"] + args, check=True)


def encode_segment(seg, out, lab, parts):
    frames = seg.get("frames")
    fade = f"fade=t=in:st=0:n={FADE},fade=t=out:s={max(frames - FADE, 0)}:n={FADE}" if frames else ""
    if seg["kind"] == "card":
        frames = int(seg["seconds"] * FPS)
        fade = f"fade=t=in:s=0:n={FADE},fade=t=out:s={frames - FADE}:n={FADE}"
        run(["-loop", "1", "-framerate", str(FPS), "-i", os.path.join(parts, seg["image"]),
             "-frames:v", str(frames), "-vf", f"scale=1920:1080,format=yuv420p,{fade}",
             "-c:v", "libx264", "-crf", "17", "-preset", "slow", "-r", str(FPS), out])
        return
    first, last = seg["from"], seg["to"]
    speed = float(seg.get("speed", 1.0))   # 0.5: half speed (each recorded frame shown twice)
    frames = int(round((last - first + 1) / speed))
    fade = f"fade=t=in:s=0:n={FADE},fade=t=out:s={frames - FADE}:n={FADE}"
    src = os.path.join(lab, seg["take"], "Wrestle_%05d.png")
    inputs = ["-framerate", f"{FPS * speed:g}", "-start_number", str(first), "-i", src]
    if seg.get("caption"):
        inputs += ["-loop", "1", "-framerate", str(FPS), "-i", os.path.join(parts, seg["caption"])]
        vf = f"[0:v]fps={FPS},scale=1920:1080[b];[b][1:v]overlay=0:0:shortest=1,format=yuv420p,{fade}[v]"
        run(inputs + ["-frames:v", str(frames), "-filter_complex", vf, "-map", "[v]",
                      "-c:v", "libx264", "-crf", "17", "-preset", "slow", "-r", str(FPS), out])
    else:
        run(inputs + ["-frames:v", str(frames), "-vf", f"fps={FPS},scale=1920:1080,format=yuv420p,{fade}",
                      "-c:v", "libx264", "-crf", "17", "-preset", "slow", "-r", str(FPS), out])


def main():
    out, spec_path = sys.argv[1], sys.argv[2]
    spec = json.load(open(spec_path, encoding="utf-8"))
    lab, parts = spec["lab"], spec["parts"]
    work = os.path.join(os.path.dirname(out), "segments")
    os.makedirs(work, exist_ok=True)
    names = []
    for i, seg in enumerate(spec["segments"]):
        name = os.path.join(work, f"seg{i:02d}.mp4")
        encode_segment(seg, name, lab, parts)
        names.append(name)
        print("segment", i, seg.get("take", seg.get("image")), "ok")
    listing = os.path.join(work, "list.txt")
    with open(listing, "w", encoding="utf-8") as f:
        for n in names:
            f.write(f"file '{n.replace(os.sep, '/')}'\n")
    joined = os.path.join(work, "joined.mp4")
    run(["-f", "concat", "-safe", "0", "-i", listing, "-c", "copy", joined])
    run(["-i", joined, "-f", "lavfi", "-i", "anullsrc=channel_layout=stereo:sample_rate=48000",
         "-c:v", "copy", "-c:a", "aac", "-b:a", "128k", "-shortest", "-movflags", "+faststart", out])
    print("trailer", out)


if __name__ == "__main__":
    main()
