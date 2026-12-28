#include <pthread.h>
#include <stdio.h>
#include <sys/mman.h>
#include <math.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>
#include <stdlib.h>
#include <algorithm>
#include <stdatomic.h>
#include <string.h>

using namespace std;

typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned int DWORD;
typedef int LONG;

struct tagBITMAPFILEHEADER
{
    WORD bfType;
    DWORD bfSize;
    WORD bfReserved1;
    WORD bfReserved2;
    DWORD bfOffBits;
};

struct tagBITMAPINFOHEADER
{
    DWORD biSize;
    LONG biWidth;
    LONG biHeight;
    WORD biPlanes;
    WORD biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    LONG biXPelsPerMeter;
    LONG biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
};

struct hufflist
{
public:
    int cv = -1;
    char binary[100] = {};
};

void decodeChannel(BYTE* data,
                   BYTE* bdata,
                   int bc,
                   hufflist* hl,
                   int channel,
                   int width,
                   int height,
                   int realRowSize,
                   int divisor)
{
    char binary[100];
    binary[0] = 0;

    int decoded = 0;
    int pixelCount = width * height;

    for(int i = 0; i < bc && decoded < pixelCount; i++)
    {
        int byteindex = i / 8;
        int bitindex = 7 - i % 8;
        BYTE mask = 1 << bitindex;
        char bit = '0';

        if(bdata[byteindex] & mask)
            bit = '1';

        int length = strlen(binary);
        binary[length] = bit;
        binary[length + 1] = 0;

        for(int j = 0; j < 256; j++)
        {
            if(hl[j].cv == -1)
                continue;

            if(strcmp(binary, hl[j].binary) == 0)
            {
                int x = decoded % width;
                int y = decoded / width;
                int pixelIndex =
                    y * realRowSize +
                    x * 3 +
                    channel;

                data[pixelIndex] = hl[j].cv * divisor;
                decoded++;
                binary[0] = 0;
                break;
            }
        }
    }
}

int main(int argc, char** argv)
{
    if(argc != 3)
        return 1;

    FILE* file = fopen(argv[1], "rb");

    if(!file)
        return 1;

    tagBITMAPFILEHEADER fh;
    tagBITMAPINFOHEADER fih;

    fread(&fh.bfType, 2, 1, file);
    fread(&fh.bfSize, 4, 1, file);
    fread(&fh.bfReserved1, 2, 1, file);
    fread(&fh.bfReserved2, 2, 1, file);
    fread(&fh.bfOffBits, 4, 1, file);

    fread(&fih, sizeof(fih), 1, file);

    int divisor;
    fread(&divisor, sizeof(int), 1, file);

    hufflist blueList[256];
    hufflist greenList[256];
    hufflist redList[256];

    fread(blueList, sizeof(hufflist) * 256, 1, file);
    fread(greenList, sizeof(hufflist) * 256, 1, file);
    fread(redList, sizeof(hufflist) * 256, 1, file);

    int blueBits;
    int greenBits;
    int redBits;

    fread(&blueBits, sizeof(int), 1, file);
    fread(&greenBits, sizeof(int), 1, file);
    fread(&redBits, sizeof(int), 1, file);

    int blueBytes = (blueBits + 7) / 8;
    int greenBytes = (greenBits + 7) / 8;
    int redBytes = (redBits + 7) / 8;

    BYTE* blueData = new BYTE[blueBytes];
    BYTE* greenData = new BYTE[greenBytes];
    BYTE* redData = new BYTE[redBytes];

    fread(blueData, blueBytes, 1, file);
    fread(greenData, greenBytes, 1, file);
    fread(redData, redBytes, 1, file);
    fclose(file);

    int rowSize = 3 * fih.biWidth;
    int padding = (4 - rowSize % 4) % 4;
    int realRowSize = rowSize + padding;
    int imageSize = realRowSize * fih.biHeight;

    BYTE* data = (BYTE*)malloc(imageSize);

    for(int i = 0; i < imageSize; i++)
        data[i] = 0;

    decodeChannel(data,
                  blueData,
                  blueBits,
                  blueList,
                  0,
                  fih.biWidth,
                  fih.biHeight,
                  realRowSize,
                  divisor);

    decodeChannel(data,
                  greenData,
                  greenBits,
                  greenList,
                  1,
                  fih.biWidth,
                  fih.biHeight,
                  realRowSize,
                  divisor);

    decodeChannel(data,
                  redData,
                  redBits,
                  redList,
                  2,
                  fih.biWidth,
                  fih.biHeight,
                  realRowSize,
                  divisor);

    FILE* outputFile = fopen(argv[2], "wb");

    fih.biSizeImage = imageSize;
    fh.bfSize = fh.bfOffBits + imageSize;

    fwrite(&fh.bfType, 2, 1, outputFile);
    fwrite(&fh.bfSize, 4, 1, outputFile);
    fwrite(&fh.bfReserved1, 2, 1, outputFile);
    fwrite(&fh.bfReserved2, 2, 1, outputFile);
    fwrite(&fh.bfOffBits, 4, 1, outputFile);
    fwrite(&fih, sizeof(fih), 1, outputFile);
    fwrite(data, imageSize, 1, outputFile);

    fclose(outputFile);

    delete[] blueData;
    delete[] greenData;
    delete[] redData;
    free(data);

    return 0;
}
