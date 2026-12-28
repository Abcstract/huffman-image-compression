# Huffman Image Compression

## Project Overview

An image compression and decompression tool built in C++ using Huffman coding, multithreading, and a custom binary file format. The program supports both lossy and lossless compression through adjustable quality levels.

## Features

- Huffman encoding and decoding
- Separate Huffman trees for RGB color channels
- Multithreaded color frequency counting using POSIX threads
- Configurable compression quality (1–10)
- Bitwise operations for storing compressed data
- Custom `.zzz` compressed file format
- 24-bit BMP image processing

## How It Works

The compression program counts the frequency of pixel values for each RGB color channel using separate threads. These frequencies are used to construct Huffman trees, which assign shorter binary codes to more frequently occurring values. The encoded pixel values are packed into bytes using bitwise operations and stored alongside the necessary header information and Huffman tables.

The decompression program reads this information to decode the compressed data and reconstruct the image. Lower quality settings reduce the number of possible color values before compression, allowing for greater compression at the cost of image quality.

## Compression Results

| Quality | File Size (bytes) | Size Reduction |
|---------|------------------:|---------------:|
| Original | 1,158,816 | — |
| 10 (Lossless) | 1,160,246 | -0.12% |
| 1 (Lossy) | 694,043 | 40.11% |

Lossless compression produced a slightly larger file due to the additional information stored in the compressed file. Lossy compression at quality 1 reduced the file size by approximately 40.1%.

## Example Results

| Original | Lossless | Lossy |
|:--------:|:--------:|:-----:|
| ![Original](examples/original.bmp) | ![Lossless](examples/lossless.bmp) | ![Lossy](examples/lossy.bmp) |

## Build and Usage

### Requirements

- C++ compiler
- POSIX threads
- macOS or Linux

### Compilation

```bash
g++ compress.cpp -o compress -pthread
g++ decompress.cpp -o decompress -pthread
```

### Compression

```bash
./compress examples/original.bmp 10
```

Quality ranges from 1 (highest lossy compression) to 10 (lossless compression).

### Decompression

```bash
./decompress examples/original.bmp.zzz output.bmp
```

## Project Background

This project was completed as part of CSC 2050: System Software Mechanics at Cal Poly SLO during Fall 2026. However, all code was written by me.
