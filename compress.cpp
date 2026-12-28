#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <math.h>
#include <unistd.h>
#include <sys/wait.h>
#include <time.h>
#include <stdlib.h>
#include <algorithm>
#include <stdatomic.h>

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

struct te
{
    BYTE cv;
    int n;
    te* l = NULL, *r = NULL;
};

struct sortarray
{
    BYTE cv = 0;
    int n = 0;
    te* ref = NULL;
};

bool sorter(sortarray& a, sortarray& b)
{
    return a.n > b.n;
}

struct hufflist
{
public:
    int cv = -1;
    char binary[100] = {};
};

void traversetree(hufflist* hl, int* c, te* p, char* bin)
{
    if(!p->l && !p->r)
    {
        if(bin[0] == 0)
        {
            hl[*c].binary[0] = '0';
            hl[*c].binary[1] = 0;
        }
        else
            strcpy(hl[*c].binary, bin);

        hl[*c].cv = p->cv;
        (*c)++;
    }

    if(p->l)
    {
        strcat(bin, "0");
        traversetree(hl, c, p->l, bin);
        int len = strlen(bin);
        bin[len - 1] = 0;
    }

    if(p->r)
    {
        strcat(bin, "1");
        traversetree(hl, c, p->r, bin);
        int len = strlen(bin);
        bin[len - 1] = 0;
    }
}

void stuff_bit(BYTE* bdata, char bin, int* bc)
{
    BYTE b = 0;

    if(bin == '1') b = 1;

    int byteindex = *bc / 8;
    int lshift = 8 - *bc % 8 - 1;

    b = b << lshift;
    bdata[byteindex] = bdata[byteindex] | b;

    (*bc)++;
}

te* makeTree(sortarray ra[256])
{
    int amount = 0;
    int only = 0;

    for(int i = 0; i < 256; i++)
    {
        if(ra[i].n > 0)
        {
            amount++;
            only = i;
        }
    }

    if(amount == 0)
        return NULL;

    if(amount == 1)
    {
        te* head = new te;
        head->cv = ra[only].cv;
        head->n = ra[only].n;
        return head;
    }

    sort(ra, ra + 256, sorter);

    te* head = 0;

    for(int i = 255; i > 0; i--)
    {
        if(ra[i].n == 0)
            continue;

        te* l = ra[i].ref;
        te* r = ra[i - 1].ref;

        if(!l)
        {
            l = new te;
            l->cv = ra[i].cv;
            l->n = ra[i].n;
        }

        if(!r)
        {
            r = new te;
            r->cv = ra[i - 1].cv;
            r->n = ra[i - 1].n;
        }

        te* parent = new te;
        parent->l = l;
        parent->r = r;
        parent->n = l->n + r->n;

        ra[i].n = 0;
        ra[i - 1].n = parent->n;
        ra[i - 1].ref = parent;

        sort(ra, ra + 256, sorter);

        if(i == 1)
            head = parent;
    }

    return head;
}

void deleteTree(te* p)
{
    if(!p)
        return;

    deleteTree(p->l);
    deleteTree(p->r);
    delete p;
}

struct ThreadData
{
    BYTE* data;
    int width;
    int height;
    int realRowSize;
    int divisor;
    int channel;
    sortarray* ra;
};

void* countColors(void* argument)
{
    ThreadData* data = (ThreadData*)argument;

    for(int y = 0; y < data->height; y++)
    {
        for(int x = 0; x < data->width; x++)
        {
            int index =
                y * data->realRowSize +
                x * 3 +
                data->channel;

            BYTE value = data->data[index] / data->divisor;

            data->ra[value].cv = value;
            data->ra[value].n++;
        }
    }

    return NULL;
}

int main(int argc, char* argv[])
{
    if(argc != 3)
        return 1;

    FILE* file = fopen(argv[1], "rb");
    int quality = atoi(argv[2]);
    char outputName[300];

    strcpy(outputName, argv[1]);
    strcat(outputName, ".zzz");

    if(!file || quality < 1 || quality > 10)
        return 1;

    tagBITMAPFILEHEADER fh;
    tagBITMAPINFOHEADER fih;

    fread(&fh.bfType, 2, 1, file);
    fread(&fh.bfSize, 4, 1, file);
    fread(&fh.bfReserved1, 2, 1, file);
    fread(&fh.bfReserved2, 2, 1, file);
    fread(&fh.bfOffBits, 4, 1, file);
    fread(&fih, sizeof(fih), 1, file);

    int rowSize = 3 * fih.biWidth;
    int padding = (4 - rowSize % 4) % 4;
    int realRowSize = rowSize + padding;
    int imageSize = realRowSize * fih.biHeight;

    BYTE* data = (BYTE*)malloc(imageSize);
    fread(data, imageSize, 1, file);
    fclose(file);

    sortarray blue[256];
    sortarray green[256];
    sortarray red[256];

    for(int i = 0; i < 256; i++)
    {
        blue[i].cv = i;
        green[i].cv = i;
        red[i].cv = i;
    }

    int divisor = 11 - quality;

    ThreadData td[3];
    pthread_t threads[3];

    td[0].data = data;
    td[0].width = fih.biWidth;
    td[0].height = fih.biHeight;
    td[0].realRowSize = realRowSize;
    td[0].divisor = divisor;
    td[0].channel = 0;
    td[0].ra = blue;

    td[1].data = data;
    td[1].width = fih.biWidth;
    td[1].height = fih.biHeight;
    td[1].realRowSize = realRowSize;
    td[1].divisor = divisor;
    td[1].channel = 1;
    td[1].ra = green;

    td[2].data = data;
    td[2].width = fih.biWidth;
    td[2].height = fih.biHeight;
    td[2].realRowSize = realRowSize;
    td[2].divisor = divisor;
    td[2].channel = 2;
    td[2].ra = red;

    pthread_create(&threads[0], NULL, countColors, &td[0]);
    pthread_create(&threads[1], NULL, countColors, &td[1]);
    pthread_create(&threads[2], NULL, countColors, &td[2]);

    pthread_join(threads[0], NULL);
    pthread_join(threads[1], NULL);
    pthread_join(threads[2], NULL);

    te* blueHead = makeTree(blue);
    te* greenHead = makeTree(green);
    te* redHead = makeTree(red);

    hufflist blueList[256];
    hufflist greenList[256];
    hufflist redList[256];

    int blueCount = 0;
    int greenCount = 0;
    int redCount = 0;

    char bin[100];
    bin[0] = 0;
    traversetree(blueList, &blueCount, blueHead, bin);

    bin[0] = 0;
    traversetree(greenList, &greenCount, greenHead, bin);

    bin[0] = 0;
    traversetree(redList, &redCount, redHead, bin);

    int bdataSize = imageSize / 3;
    BYTE* blueData = new BYTE[bdataSize];
    BYTE* greenData = new BYTE[bdataSize];
    BYTE* redData = new BYTE[bdataSize];

    for(int i = 0; i < bdataSize; i++)
    {
        blueData[i] = 0;
        greenData[i] = 0;
        redData[i] = 0;
    }

    int blueBits = 0;
    int greenBits = 0;
    int redBits = 0;

    for(int y = 0; y < fih.biHeight; y++)
    for(int x = 0; x < fih.biWidth; x++)
    {
        BYTE B = data[x * 3 + y * realRowSize + 0] / divisor;
        char bp[100];

        for(int i = 0; i < blueCount; i++)
        if(blueList[i].cv == B)
        {
            strcpy(bp, blueList[i].binary);
            break;
        }

        for(int i = 0; i < strlen(bp); i++)
            stuff_bit(blueData, bp[i], &blueBits);
    }

    for(int y = 0; y < fih.biHeight; y++)
    for(int x = 0; x < fih.biWidth; x++)
    {
        BYTE G = data[x * 3 + y * realRowSize + 1] / divisor;
        char bp[100];

        for(int i = 0; i < greenCount; i++)
        if(greenList[i].cv == G)
        {
            strcpy(bp, greenList[i].binary);
            break;
        }

        for(int i = 0; i < strlen(bp); i++)
            stuff_bit(greenData, bp[i], &greenBits);
    }

    for(int y = 0; y < fih.biHeight; y++)
    for(int x = 0; x < fih.biWidth; x++)
    {
        BYTE R = data[x * 3 + y * realRowSize + 2] / divisor;
        char bp[100];

        for(int i = 0; i < redCount; i++)
        if(redList[i].cv == R)
        {
            strcpy(bp, redList[i].binary);
            break;
        }

        for(int i = 0; i < strlen(bp); i++)
            stuff_bit(redData, bp[i], &redBits);
    }

    FILE* outputFile = fopen(outputName, "wb");

    fwrite(&fh.bfType, 2, 1, outputFile);
    fwrite(&fh.bfSize, 4, 1, outputFile);
    fwrite(&fh.bfReserved1, 2, 1, outputFile);
    fwrite(&fh.bfReserved2, 2, 1, outputFile);
    fwrite(&fh.bfOffBits, 4, 1, outputFile);

    fwrite(&fih, sizeof(fih), 1, outputFile);
    fwrite(&divisor, sizeof(int), 1, outputFile);

    fwrite(blueList, sizeof(hufflist) * 256, 1, outputFile);
    fwrite(greenList, sizeof(hufflist) * 256, 1, outputFile);
    fwrite(redList, sizeof(hufflist) * 256, 1, outputFile);

    fwrite(&blueBits, sizeof(int), 1, outputFile);
    fwrite(&greenBits, sizeof(int), 1, outputFile);
    fwrite(&redBits, sizeof(int), 1, outputFile);

    int blueBytes = (blueBits + 7) / 8;
    int greenBytes = (greenBits + 7) / 8;
    int redBytes = (redBits + 7) / 8;

    fwrite(blueData, blueBytes, 1, outputFile);
    fwrite(greenData, greenBytes, 1, outputFile);
    fwrite(redData, redBytes, 1, outputFile);

    fclose(outputFile);

    deleteTree(blueHead);
    deleteTree(greenHead);
    deleteTree(redHead);
    delete[] blueData;
    delete[] greenData;
    delete[] redData;
    free(data);

    return 0;
}
