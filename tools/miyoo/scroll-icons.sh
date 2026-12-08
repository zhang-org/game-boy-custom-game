#!/bin/sh
# scroll-icons.sh SKIN_FOLDER: changes Onion's main menu icons in an unpacked "3DS mini by MarsTaco" theme (decision 0126).
# Onion shows 4 of the 5 icons. Under the selected one comes a little scroll bar: all 5 in small, yours in a white frame, and arrows.
# The theme's art isn't ours, so the result stays out of git. Needs ffmpeg. Running it again changes nothing.
set -e
cd "$1"
H=332; W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
[ "$(ffprobe -v error -show_entries stream=height -of csv=p=0 ic-app-n.png)" = 278 ] || { echo "already done, or another theme"; exit 0; }
ALL="recent favorite game app setting"
for i in $ALL; do ffmpeg -v error -y -i ic-$i-n.png -vf "crop=94:94:31:151,scale=18:18:flags=lanczos,format=rgba" "$W/$i.png"; done
arrow() { echo "color=white@0:s=10x16,format=rgba,geq=r=45:g=235:b=165:a='if(lte(abs(Y-7.5)*1.2,$1),255,0)'"; }
n=0
for i in $ALL; do
    for s in n f; do # the same height for both, so moving on always wipes the old bar. Onion centres them
        ffmpeg -v error -y -i background.png -i ic-$i-$s.png -filter_complex "[0]crop=156:$H:240:64,format=rgb24[b];[1]format=rgb24[i];[b][i]overlay=0:27:format=rgb,format=rgb24" -frames:v 1 "$W/ic-$i-$s.png"
    done
    x=$((20 + n * 24))
    F="[0]format=rgba,drawbox=$x:307:22:22:white:fill[c0];[c0][1]overlay=22:309:format=rgb[c1];[c1][2]overlay=46:309:format=rgb[c2];[c2][3]overlay=70:309:format=rgb[c3];[c3][4]overlay=94:309:format=rgb[c4];[c4][5]overlay=118:309:format=rgb[c5]"
    last=c5
    if [ $n != 0 ]; then F="$F;$(arrow X),trim=end_frame=1[l];[$last][l]overlay=5:310:format=rgb[c6]"; last=c6; fi
    if [ $n != 4 ]; then F="$F;$(arrow 9-X),trim=end_frame=1[r];[$last][r]overlay=141:310:format=rgb[c7]"; last=c7; fi
    ffmpeg -v error -y -i "$W/ic-$i-f.png" -i "$W/recent.png" -i "$W/favorite.png" -i "$W/game.png" -i "$W/app.png" -i "$W/setting.png" -filter_complex "$F;[$last]format=rgb24[o]" -map "[o]" -frames:v 1 "$W/new.png"
    mv "$W/new.png" "$W/ic-$i-f.png"
    n=$((n + 1))
done
mv "$W"/ic-*.png .
echo "scroll bar added to the main menu icons"
