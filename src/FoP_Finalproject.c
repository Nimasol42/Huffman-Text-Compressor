#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RED "\033[31m"
#define GREEN "\033[32m"
#define BLUE "\033[34m"
#define RESET "\033[0m"
#define MAGIC "HUF"
#define MAGIC_SIZE 3

typedef struct Node {
    unsigned char ch;
    unsigned int freq;
    struct Node *left, *right;
} Node;

char *strdup_custom(const char *s) {
    size_t len = strlen(s);
    char *new_str = (char *)malloc(len + 1);
    if(new_str){
        for (size_t i = 0; i <= len; i++)
            new_str[i] = s[i];
    }
    return new_str;
}

Node *create_node(unsigned char ch, unsigned int freq) {
    Node *node = (Node *)malloc(sizeof(Node));
    if (!node) {
        fprintf(stderr, RED "Memory allocation error for node\n" RESET);
        exit(1);
    }
    node->ch = ch;
    node->freq = freq;
    node->left = node->right = NULL;
    return node;
}

void free_huffman_tree(Node *root) {
    if (!root)
        return;
    free_huffman_tree(root->left);
    free_huffman_tree(root->right);
    free(root);
}

Node *build_huffman_tree(unsigned int freq[]) {
    Node *nodes[256];
    int n = 0;
    for (int i = 0; i < 256; i++) {
        if (freq[i] > 0)
            nodes[n++] = create_node((unsigned char)i, freq[i]);
    }
    if (n == 0)
        return NULL;
    while (n > 1) {
        int min1 = -1, min2 = -1;
        for (int i = 0; i < n; i++) {
            if (min1 == -1 || nodes[i]->freq < nodes[min1]->freq) {
                min2 = min1;
                min1 = i;
            } else if (min2 == -1 || nodes[i]->freq < nodes[min2]->freq) {
                min2 = i;
            }
        }
        Node *left = nodes[min1];
        Node *right = nodes[min2];
        Node *new_node = create_node(0, left->freq + right->freq);
        new_node->left = left;
        new_node->right = right;
        if (min1 < min2) {
            nodes[min1] = new_node;
            nodes[min2] = nodes[n - 1];
        } else {
            nodes[min2] = new_node;
            nodes[min1] = nodes[n - 1];
        }
        n--;
    }
    return nodes[0];
}

void generate_codes(Node *root, char **codes, char *code, int depth) {
    if (!root->left && !root->right) {
        code[depth] = '\0';
        codes[root->ch] = strdup_custom(code);
        return;
    }
    if (root->left) {
        code[depth] = '0';
        generate_codes(root->left, codes, code, depth + 1);
    }
    if (root->right) {
        code[depth] = '1';
        generate_codes(root->right, codes, code, depth + 1);
    }
}

typedef struct {
    unsigned char buffer;
    int bit_count;
    FILE *file;
} BitWriter;

void init_bit_writer(BitWriter *bw, FILE *file) {
    bw->buffer = 0;
    bw->bit_count = 0;
    bw->file = file;
}

void write_bit(BitWriter *bw, int bit) {
    bw->buffer = (bw->buffer << 1) | (bit & 1);
    bw->bit_count++;
    if(bw->bit_count == 8) {
        fputc(bw->buffer, bw->file);
        bw->bit_count = 0;
        bw->buffer = 0;
    }
}

void write_code(BitWriter *bw, const char *code) {
    for (int i = 0; code[i] != '\0'; i++)
        write_bit(bw, code[i] - '0');
}

void flush_bit_writer(BitWriter *bw) {
    if(bw->bit_count > 0) {
        bw->buffer <<= (8 - bw->bit_count);
        fputc(bw->buffer, bw->file);
        bw->buffer = 0;
        bw->bit_count = 0;
    }
}

typedef struct {
    unsigned char buffer;
    int bit_count;
    FILE *file;
} BitReader;

void init_bit_reader(BitReader *br, FILE *file) {
    br->file = file;
    br->buffer = 0;
    br->bit_count = 0;
}

int read_bit(BitReader *br) {
    if(br->bit_count == 0) {
        int c = fgetc(br->file);
        if (c == EOF)
            return -1;
        br->buffer = (unsigned char)c;
        br->bit_count = 8;
    }
    int bit = (br->buffer >> (br->bit_count - 1)) & 1;
    br->bit_count--;
    return bit;
}

int compress_file(const char *input_filename, const char *output_filename) {
    FILE *infile = fopen(input_filename, "rb");
    if (!infile) {
        fprintf(stderr, RED "Error opening input file!\n" RESET);
        return 1;
    }
    unsigned int freq[256] = {0};
    unsigned char ch;
    unsigned int filesize = 0;
    while (fread(&ch, sizeof(unsigned char), 1, infile) == 1) {
        freq[ch]++;
        filesize++;
    }
    rewind(infile);
    Node *root = build_huffman_tree(freq);
    if (!root) {
        fprintf(stderr, RED "Input file is empty or processing error.\n" RESET);
        fclose(infile);
        return 1;
    }
    char *codes[256] = {0};
    char code[256];
    generate_codes(root, codes, code, 0);
    FILE *outfile = fopen(output_filename, "wb");
    if (!outfile) {
        fprintf(stderr, RED "Error opening output file!\n" RESET);
        fclose(infile);
        free_huffman_tree(root);
        for (int i = 0; i < 256; i++)
            if(codes[i]) free(codes[i]);
        return 1;
    }
    fwrite(MAGIC, sizeof(char), MAGIC_SIZE, outfile);
    fwrite(&filesize, sizeof(unsigned int), 1, outfile);
    fwrite(freq, sizeof(unsigned int), 256, outfile);
    BitWriter bw;
    init_bit_writer(&bw, outfile);
    while (fread(&ch, sizeof(unsigned char), 1, infile) == 1)
        write_code(&bw, codes[ch]);
    flush_bit_writer(&bw);
    fclose(infile);
    fclose(outfile);
    free_huffman_tree(root);
    for (int i = 0; i < 256; i++)
        if(codes[i]) free(codes[i]);
    printf(GREEN "File compressed successfully.\n" RESET);
    return 0;
}

int decompress_file(const char *input_filename, const char *output_filename) {
    FILE *infile = fopen(input_filename, "rb");
    if (!infile) {
        fprintf(stderr, RED "Error opening input file!\n" RESET);
        return 1;
    }
    char magic_read[MAGIC_SIZE];
    if (fread(magic_read, sizeof(char), MAGIC_SIZE, infile) != MAGIC_SIZE) {
        fprintf(stderr, RED "Error reading file header.\n" RESET);
        fclose(infile);
        return 1;
    }
    if (strncmp(magic_read, MAGIC, MAGIC_SIZE) != 0) {
        fprintf(stderr, RED "Invalid file format.\n" RESET);
        fclose(infile);
        return 1;
    }
    unsigned int filesize;
    fread(&filesize, sizeof(unsigned int), 1, infile);
    unsigned int freq[256];
    fread(freq, sizeof(unsigned int), 256, infile);
    Node *root = build_huffman_tree(freq);
    if (!root) {
        fprintf(stderr, RED "Error rebuilding Huffman tree.\n" RESET);
        fclose(infile);
        return 1;
    }
    FILE *outfile = fopen(output_filename, "wb");
    if (!outfile) {
        fprintf(stderr, RED "Error opening output file!\n" RESET);
        free_huffman_tree(root);
        fclose(infile);
        return 1;
    }
    BitReader br;
    init_bit_reader(&br, infile);
    unsigned int count = 0;
    Node *current = root;
    while (count < filesize) {
        int bit = read_bit(&br);
        if (bit == -1) {
            fprintf(stderr, RED "Error reading compressed data.\n" RESET);
            break;
        }
        if (bit == 0)
            current = current->left;
        else
            current = current->right;
        if (!current->left && !current->right) {
            fputc(current->ch, outfile);
            count++;
            current = root;
        }
    }
    fclose(infile);
    fclose(outfile);
    free_huffman_tree(root);
    printf(GREEN "File decompressed successfully.\n" RESET);
    return 0;
}

void print_help(const char *prog_name) {
    printf(BLUE "Usage: %s [option] <input file> <output file>\n", prog_name);
    printf("Options:\n");
    printf("  -c   Compression\n");
    printf("  -d   Decompression\n");
    printf("  -h   Help\n" RESET);
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        print_help(argv[0]);
        return 1;
    }
    if (strcmp(argv[1], "-h") == 0) {
        print_help(argv[0]);
        return 0;
    }
    if (argc < 4) {
        fprintf(stderr, RED "Error: Insufficient arguments.\n" RESET);
        print_help(argv[0]);
        return 1;
    }
    if (strcmp(argv[1], "-c") == 0)
        return compress_file(argv[2], argv[3]);
    else if (strcmp(argv[1], "-d") == 0)
        return decompress_file(argv[2], argv[3]);
    else {
        fprintf(stderr, RED "Unknown option: %s\n" RESET, argv[1]);
        print_help(argv[0]);
        return 1;
    }
}