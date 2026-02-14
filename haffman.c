#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

// ------------------- Structures -------------------
typedef struct MinHeapNode {
    unsigned char data;          // character (0-255)
    unsigned freq;               // frequency
    struct MinHeapNode *left, *right;
} MinHeapNode;

typedef struct MinHeap {
    unsigned size;
    unsigned capacity;
    MinHeapNode **array;
} MinHeap;

// For codes table
char huffmanCodes[256][256];     // max code length \~255 bits (but usually <30)
int codeLengths[256];

// ------------------- Min Heap Functions -------------------
MinHeapNode* newNode(unsigned char data, unsigned freq) {
    MinHeapNode* temp = (MinHeapNode*)malloc(sizeof(MinHeapNode));
    temp->data = data;
    temp->freq = freq;
    temp->left = temp->right = NULL;
    return temp;
}

MinHeap* createMinHeap(unsigned capacity) {
    MinHeap* minHeap = (MinHeap*)malloc(sizeof(MinHeap));
    minHeap->size = 0;
    minHeap->capacity = capacity;
    minHeap->array = (MinHeapNode**)malloc(minHeap->capacity * sizeof(MinHeapNode*));
    return minHeap;
}

void swapMinHeapNode(MinHeapNode** a, MinHeapNode** b) {
    MinHeapNode* t = *a;
    *a = *b;
    *b = t;
}

void minHeapify(MinHeap* minHeap, int idx) {
    int smallest = idx;
    int left = 2 * idx + 1;
    int right = 2 * idx + 2;

    if (left < minHeap->size && minHeap->array[left]->freq < minHeap->array[smallest]->freq)
        smallest = left;

    if (right < minHeap->size && minHeap->array[right]->freq < minHeap->array[smallest]->freq)
        smallest = right;

    if (smallest != idx) {
        swapMinHeapNode(&minHeap->array[smallest], &minHeap->array[idx]);
        minHeapify(minHeap, smallest);
    }
}

int isSizeOne(MinHeap* minHeap) {
    return (minHeap->size == 1);
}

MinHeapNode* extractMin(MinHeap* minHeap) {
    MinHeapNode* temp = minHeap->array[0];
    minHeap->array[0] = minHeap->array[minHeap->size - 1];
    --minHeap->size;
    minHeapify(minHeap, 0);
    return temp;
}

void insertMinHeap(MinHeap* minHeap, MinHeapNode* minHeapNode) {
    ++minHeap->size;
    int i = minHeap->size - 1;
    while (i && minHeapNode->freq < minHeap->array[(i - 1) / 2]->freq) {
        minHeap->array[i] = minHeap->array[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    minHeap->array[i] = minHeapNode;
}

void buildMinHeap(MinHeap* minHeap) {
    int n = minHeap->size - 1;
    for (int i = (n - 1) / 2; i >= 0; --i)
        minHeapify(minHeap, i);
}

MinHeap* createAndBuildMinHeap(unsigned freq[], int uniqueCount) {
    MinHeap* minHeap = createMinHeap(uniqueCount);
    for (int i = 0; i < 256; ++i) {
        if (freq[i] > 0)
            insertMinHeap(minHeap, newNode((unsigned char)i, freq[i]));
    }
    return minHeap;
}

// ------------------- Huffman Tree Build -------------------
MinHeapNode* buildHuffmanTree(unsigned freq[]) {
    MinHeap* minHeap = createAndBuildMinHeap(freq, 256);  // max 256 symbols

    while (!isSizeOne(minHeap)) {
        MinHeapNode *left = extractMin(minHeap);
        MinHeapNode *right = extractMin(minHeap);

        MinHeapNode *top = newNode('$', left->freq + right->freq);
        top->left = left;
        top->right = right;

        insertMinHeap(minHeap, top);
    }
    return extractMin(minHeap);
}

// ------------------- Generate Codes -------------------
void storeCodes(MinHeapNode* root, char str[], int top) {
    if (root->left) {
        str[top] = '0';
        storeCodes(root->left, str, top + 1);
    }

    if (root->right) {
        str[top] = '1';
        storeCodes(root->right, str, top + 1);
    }

    if (!root->left && !root->right) {
        str[top] = '\0';
        strcpy(huffmanCodes[(unsigned char)root->data], str);
        codeLengths[(unsigned char)root->data] = top;
    }
}

// ------------------- Compress File -------------------
void compressFile(const char* inputFile, const char* outputFile) {
    FILE *in = fopen(inputFile, "rb");
    if (!in) { printf("Error opening input file!\n"); return; }

    unsigned freq[256] = {0};
    int ch;
    long fileSize = 0;
    while ((ch = fgetc(in)) != EOF) {
        freq[(unsigned char)ch]++;
        fileSize++;
    }
    rewind(in);

    MinHeapNode* root = buildHuffmanTree(freq);

    char temp[256] = {0};
    storeCodes(root, temp, 0);

    FILE *out = fopen(outputFile, "wb");
    if (!out) { printf("Error creating output file!\n"); fclose(in); return; }

    // Write header: original size (for decompress padding check)
    fwrite(&fileSize, sizeof(long), 1, out);

    // Write frequency table (256 * 4 bytes = simple way)
    fwrite(freq, sizeof(unsigned), 256, out);

    // Now compress data
    unsigned char buffer = 0;
    int bitCount = 0;

    while ((ch = fgetc(in)) != EOF) {
        char* code = huffmanCodes[(unsigned char)ch];
        for (int i = 0; code[i]; i++) {
            buffer = (buffer << 1) | (code[i] - '0');
            bitCount++;
            if (bitCount == 8) {
                fputc(buffer, out);
                buffer = 0;
                bitCount = 0;
            }
        }
    }

    // Write remaining bits + padding info
    if (bitCount > 0) {
        buffer <<= (8 - bitCount);
        fputc(buffer, out);
        // You can write padding bits count if needed
    }

    fclose(in);
    fclose(out);
    printf("Compression done! Output: %s\n", outputFile);
}

// ------------------- Decompress File -------------------
void decompressFile(const char* inputFile, const char* outputFile) {
    FILE *in = fopen(inputFile, "rb");
    if (!in) { printf("Error opening compressed file!\n"); return; }

    long originalSize;
    fread(&originalSize, sizeof(long), 1, in);

    unsigned freq[256];
    fread(freq, sizeof(unsigned), 256, in);

    MinHeapNode* root = buildHuffmanTree(freq);

    FILE *out = fopen(outputFile, "wb");
    if (!out) { fclose(in); return; }

    MinHeapNode* current = root;
    unsigned char byte;
    int bitsRead = 0;
    long decompressed = 0;

    while (fread(&byte, sizeof(unsigned char), 1, in) == 1 && decompressed < originalSize) {
        for (int bit = 7; bit >= 0; bit--) {
            int bitVal = (byte >> bit) & 1;
            current = bitVal ? current->right : current->left;

            if (!current->left && !current->right) {
                fputc(current->data, out);
                decompressed++;
                current = root;
                if (decompressed >= originalSize) break;
            }
        }
    }

    fclose(in);
    fclose(out);
    printf("Decompression done! Output: %s\n", outputFile);
}

// ------------------- Main Menu -------------------
int main() {
    int choice;
    char input[256], output[256];

    printf("=== Huffman File Compressor/Decompressor ===\n");

    while (1) {
        printf("\n1. Compress File\n2. Decompress File\n3. Exit\nChoice: ");
        scanf("%d", &choice);
        getchar(); // clear newline

        if (choice == 3) break;

        printf("Enter input file name: ");
        fgets(input, sizeof(input), stdin);
        input[strcspn(input, "\n")] = 0;

        printf("Enter output file name: ");
        fgets(output, sizeof(output), stdin);
        output[strcspn(output, "\n")] = 0;

        if (choice == 1)
            compressFile(input, output);
        else if (choice == 2)
            decompressFile(input, output);
        else
            printf("Invalid choice!\n");
    }

    printf("Thank you! Exiting...\n");
    return 0;
}