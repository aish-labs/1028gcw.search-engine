# COMP1028 Group Coursework

Title: Document Search and Information Retrieval System in C

## Build

> [!TIP]
> `make` is required to build. On MSYS2/Windows: `pacman -S make`

```bash
make all    # build app & bench
make app    # main interactive search engine
make bench  # standalone benchmark & evaluation tool
make clean  # remove binaries
```

## Usage

### Interactive Search Engine (`app`)

```bash
./app [collection_folder]
```

If no path is given, the current working directory is used. Only `.txt` files are loaded.
The index is automatically cached in `index.dat` and reused when all document paths and FNV-1a hashes remain unchanged.

### Benchmark & Evaluation (`bench`)

```bash
# Linear scan vs inverted index (writes benchmark.csv)
./bench <corpus_dir> [query ...]

# Precision@K, Recall@K, MRR (writes eval_report.txt)
./bench eval <corpus_dir> <queries_file> <qrels_file> [top_k]
```
