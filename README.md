# COMP1028 Group Coursework

Title: Document Search and Information Retrieval System in C

## Build

> [!TIP]
> `make` is required to build. On MSYS2/Windows: `pacman -S make`

```bash
make all    # build app & bench
make app    # main program
make bench  # benchmark & evaluation tool
make clean  # remove built files
```

## Usage

### Main Program (`app`)

```bash
./app [collection_folder]
```

If no path is given, the current working directory is used. Only `.txt` files are loaded.
The index is cached in `index.dat` and loaded again automatically if no file paths or hashes have changed.

### Benchmark & Evaluation (`bench`)

```bash
# Compare linear scan and inverted index speed (saves to benchmark.csv)
./bench <folder> [query ...]

# Calculate Precision@K, Recall@K, MRR (saves to eval_report.txt)
./bench eval <folder> <queries_file> <qrels_file> [top_k]
```
