# Revolution Audio Converter

[Русский](README.md) · **English**

**Windows 10/11 x64** · Version **2.8.8** · By **CuriSRustY**

[Download the Windows EXE](https://github.com/curtisrusty/Revolution-Audio-Converter/releases/download/v2.8.8/Revolution-Audio-Converter-2.8.8-x64.exe) · [All releases](https://github.com/curtisrusty/Revolution-Audio-Converter/releases)

A Windows desktop app for Nintendo game audio. Extract voice clips, convert WAV, MP3 and FLAC inputs into game formats, and process entire folders in a single batch. The interface is available in English and Russian.

## Quick start

1. Download and run the EXE. No installer is required.
2. Drop files or a folder into the window. Select a track and press **Play** to preview it.
3. Choose an output format. For example, select **WAV** to extract voice clips from BWAV files.
4. By default, each result is saved next to its source. To use one output folder, clear **Save next to source files** and click **Browse**.
5. Click **Convert**. Check the activity log for results and skipped files.

## Supported formats

| Format | Read | Write |
| --- | :---: | :---: |
| 16-bit PCM WAV | Yes | Yes |
| BRSTM, BCSTM, BFSTM | Yes | Yes |
| BWAV, BCWAV, BFWAV | Yes | Yes |
| IDSP, MP3, FLAC | Yes | — |

Support depends on the codec inside each file. BWAV codec 2 supports preview and WAV export through the bundled vgmstream decoder. MP3 and FLAC input requires Windows media components and uses a 16-bit PCM intermediate.

## Features

- Batch processing of folders and subfolders, file inspection and cancellation.
- Preview playback with seeking and Windows default, WASAPI or waveOut device selection.
- Loop points and channel settings for game formats.
- Append 12 seconds of silence or trim the final 12 seconds of each track. Trimming skips tracks of 12 seconds or less.
- Light and dark themes, expandable activity log and automatic scrolling.

## Project

[Support the author via PayPal](https://www.paypal.com/paypalme/CurtiSRustYx) · [Report an issue](https://github.com/curtisrusty/Revolution-Audio-Converter/issues)

Based on [OpenRevolution 2.9.0](https://github.com/ic-scm/openrevolution). [Project license](LICENSE). The [vgmstream](https://github.com/vgmstream/vgmstream) decoder and its dependencies are distributed as binaries. [vgmstream license](vgmstream/COPYING).
