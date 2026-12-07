#include "engine.h"
#include "index/persist.h"
#include "ui.h"
#include <stdio.h>
#include <string.h>

int main(int argc, char *argv[]) {
    if (argc == 2 && (!strcmp(argv[1], "-h") || !strcmp(argv[1], "--help"))) {
        printf("Usage: %s [collection_folder]\n", argv[0]);
        return 0;
    }
    if (argc > 2) {
        fprintf(stderr, "Usage: %s [collection_folder]\n", argv[0]);
        return 1;
    }

    Engine engine;
    engine_init(&engine);

    const char *folder_path = (argc == 2) ? argv[1] : ".";
    int error = engine_load_collection(&engine, folder_path);
    if (error == 0) {
        printf("Loaded %zu .txt document(s) from %s.\n", engine.file_count, engine.root);
        if (engine.index_built) {
            printf("Loaded cached index from %s (%zu terms, %zu postings).\n",
                   DEFAULT_INDEX_FILE, engine.index.word_count, engine.index.posting_count);
        }
    } else if (error == -2) {
        printf("No .txt files in \"%s\"; use option 1.\n", folder_path);
    } else {
        printf("Cannot open \"%s\"; use option 1.\n", folder_path);
    }

    ui_run(&engine);
    engine_free(&engine);
    return 0;
}
