#!/bin/bash
set -eu
cd "$(dirname "$0")/ffmpeg-9.1"
./configure --disable-autodetect --disable-debug --disable-doc --disable-network --disable-programs --enable-ffmpeg \
 --disable-everything --enable-v4l2-m2m --enable-pthreads --enable-protocol=file,pipe,fd \
 --enable-decoder=h264,h264_v4l2m2m,aac,mp3,opus,flac,pcm_s16le,ac3,rawvideo \
 --enable-parser=h264,aac,ac3,mpegaudio,opus,flac --enable-bsf=h264_mp4toannexb,extract_extradata,aac_adtstoasc \
 --enable-demuxer=h264,matroska,mov,mpegts,mpegps,avi,flv,rawvideo \
 --enable-muxer=rawvideo,null,framemd5,framehash,hash,md5,matroska,mp4,h264,nut,yuv4mpegpipe,wav \
 --enable-encoder=rawvideo,wrapped_avframe,pcm_s16le,flac,aac \
 --enable-filter=scale,format,aresample,aformat,crop,split,trim,atrim,fps,transpose,setsar,showinfo
grep -q '^#define CONFIG_H264_V4L2M2M_DECODER 1' config_components.h
make -j6 ffmpeg
