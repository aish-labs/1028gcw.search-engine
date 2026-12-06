#include "persist.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char FILE_HEADER[4] = { 'S', 'I', 'D', 'X' };

static void write_uint64(FILE *file, uint64_t value) {
    fwrite(&value, sizeof value, 1, file);
}

static void write_string(FILE *file, const char *text) {
    uint32_t length = (uint32_t)strlen(text);
    fwrite(&length, sizeof length, 1, file);
    fwrite(text, 1, length, file);
}

static int read_uint64(FILE *file, uint64_t *value) {
    return fread(value, sizeof *value, 1, file) == 1 ? 0 : -3;
}

static int read_string(FILE *file, char **result) {
    uint32_t length;
    if (fread(&length, sizeof length, 1, file) != 1) return -3;

    char *buffer = malloc((size_t)length + 1);
    if (!buffer) return -2;

    if (length > 0 && fread(buffer, 1, length, file) != length) {
        free(buffer);
        return -3;
    }

    buffer[length] = '\0';
    *result = buffer;
    return 0;
}

int index_save(const char *path, const char *root,
               const FileEntry files[], const size_t doc_words[], size_t file_count,
               size_t total_words, const Index *index) {
    if (!path || !root || !index) return -1;

    FILE *file = fopen(path, "wb");
    if (!file) return -1;

    fwrite(FILE_HEADER, 1, sizeof FILE_HEADER, file);
    write_string(file, root);
    write_uint64(file, file_count);
    write_uint64(file, total_words);

    for (size_t i = 0; i < file_count; i++) {
        write_uint64(file, files[i].hash);
        write_uint64(file, doc_words[i]);
        write_string(file, files[i].path);
    }

    write_uint64(file, index->word_count);
    for (const Term *term = index->head; term; term = term->next) {
        write_string(file, term->word);

        uint64_t posting_count = 0;
        for (const Posting *posting = term->head; posting; posting = posting->next) {
            posting_count++;
        }
        write_uint64(file, posting_count);

        for (const Posting *posting = term->head; posting; posting = posting->next) {
            write_uint64(file, posting->doc_id);
            write_uint64(file, posting->count);
        }
    }

    fflush(file);
    int has_error = ferror(file);
    fclose(file);
    if (has_error) return -1;

    return 0;
}

int index_load(const char *path, char **root,
               FileEntry *files[], size_t *doc_words[], size_t *file_count,
               size_t *total_words, Index *index) {
    if (!path || !root || !files || !doc_words || !file_count || !total_words || !index) {
        return -1;
    }

    FILE *file = fopen(path, "rb");
    if (!file) return -1;

    char header[4];
    char *loaded_root = NULL;
    char *word = NULL;
    FileEntry *loaded_files = NULL;
    size_t *loaded_doc_words = NULL;
    uint64_t saved_file_count = 0;
    uint64_t saved_total_words = 0;
    uint64_t term_count = 0;
    Index loaded_index = {0};
    int error_code = -3;

    if (fread(header, 1, sizeof header, file) != sizeof header) goto fail;
    if (memcmp(header, FILE_HEADER, sizeof FILE_HEADER) != 0) goto fail;

    error_code = read_string(file, &loaded_root);
    if (error_code) goto fail;

    if (read_uint64(file, &saved_file_count) || read_uint64(file, &saved_total_words)) {
        error_code = -3;
        goto fail;
    }

    if (saved_file_count > 0) {
        loaded_files = calloc((size_t)saved_file_count, sizeof(FileEntry));
        loaded_doc_words = calloc((size_t)saved_file_count, sizeof(size_t));
        if (!loaded_files || !loaded_doc_words) {
            error_code = -2;
            goto fail;
        }

        for (size_t i = 0; i < (size_t)saved_file_count; i++) {
            uint64_t word_count_in_file;
            if (read_uint64(file, &loaded_files[i].hash) ||
                read_uint64(file, &word_count_in_file)) {
                error_code = -3;
                goto fail;
            }

            error_code = read_string(file, &loaded_files[i].path);
            if (error_code) goto fail;

            loaded_doc_words[i] = (size_t)word_count_in_file;
        }
    }

    if (read_uint64(file, &term_count)) {
        error_code = -3;
        goto fail;
    }

    for (uint64_t i = 0; i < term_count; i++) {
        uint64_t posting_count;
        error_code = read_string(file, &word);
        if (error_code) goto fail;

        if (read_uint64(file, &posting_count)) {
            error_code = -3;
            goto fail;
        }

        for (uint64_t j = 0; j < posting_count; j++) {
            uint64_t doc_id;
            uint64_t count;
            if (read_uint64(file, &doc_id) || read_uint64(file, &count)) {
                error_code = -3;
                goto fail;
            }

            int add_error = index_add_posting(&loaded_index, word, doc_id, (size_t)count);
            if (add_error) {
                error_code = add_error == -2 ? -2 : -3;
                goto fail;
            }
        }

        free(word);
        word = NULL;
    }

    fclose(file);
    *root = loaded_root;
    *files = loaded_files;
    *doc_words = loaded_doc_words;
    *file_count = (size_t)saved_file_count;
    *total_words = (size_t)saved_total_words;
    *index = loaded_index;
    return 0;

fail:
    fclose(file);
    free(word);
    free(loaded_root);
    free_entries(loaded_files, (size_t)saved_file_count);
    free(loaded_doc_words);
    free_index(&loaded_index);
    return error_code;
}
