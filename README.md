# Project 20 – Audio Fingerprinting Song/Ad Identifier (Raspberry Pi 4)

Identifies songs or broadcast ads from microphone audio, fully offline on a Raspberry Pi 4,
using spectrogram peak-pair fingerprints and an SQLite hash database with time-offset matching.

Team: Nguyễn Diệu My (20233869), Hà Huyền Thu (20233881), Lê Thị Thảo (20233877)
Course: Embedded Multimedia Systems – HUST

## Hardware

    Raspberry Pi 4 Model B, 4 GB, Raspberry Pi OS 64-bit
    USB microphone
    7-inch HDMI display, 1024x600, USB touch (micro-HDMI port 0 + USB)



## Build
    sudo apt install -y build-essential libsqlite3-dev ffmpeg alsa-utils \
                        libsdl2-dev libsdl2-ttf-dev fonts-dejavu-core
    make

## Data
Download GTZAN (Kaggle: "GTZAN Dataset - Music Genre Classification") and copy
genres_original/ into data/. Put advertisement clips (mp3) into data/ads/.
The first 90 tracks of each genre are indexed (899 tracks; jazz.00054.wav is corrupt);
tracks 90–99 are kept out of the database to test false positives.

## Usage
    ./fp index data/genres_original --max 90         # build the database
    ./fp index data/ads --ad                         # add ads
    ./fp recog data/genres_original/rock/rock.00007.wav --start 10 --dur 5
    ./fp listen --device plughw:3,0 --seconds 8      # mic -> result in terminal
    DISPLAY=:0 ./fp listen --gui --device plughw:3,0 --loop   # mic -> HDMI touch screen
    ./fpeval data/genres_original --n 20             # WP3 robustness evaluation

## Files

    fingerprint.cpp: STFT (radix-2 FFT, NEON), peak picking, peak-pair hashing (WP1)
    database.cpp, matcher.cpp: SQLite storage, time-offset histogram matching (WP2)
    fpeval.cpp: robustness tests under white noise and MP3/AAC (WP3)
    audio.cpp: FFmpeg decoding, ALSA recording; display.cpp: SDL2 full-screen touch GUI



## Results (Raspberry Pi 4, 20 clips per cell)
Correct identification rate, by length of the test clip:

| Condition | 5 s clip | 10 s clip |
|---|---|---|
| Clean | 95% | 100% |
| White noise, SNR 20 dB | 80% | 90% |
| White noise, SNR 10 dB | 80% | 85% |
| White noise, SNR 0 dB | 85% | 95% |
| MP3 64 kbps | 85% | 95% |
| MP3 32 kbps | 80% | 95% |
| AAC 64 kbps | 95% | 90% |
| AAC 32 kbps | 100% | 80% |
| Unknown tracks wrongly identified | 0% | 0% |

Average processing time: 299 ms per clip. Unknown tracks wrongly identified: 0%.
Raw results: docs/results_pi.csv; console output: docs/out_fpeval.txt.
Full report: to be added to docs/.