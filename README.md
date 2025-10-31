# Advanced Segmented, Paged Memory Model Simulator

## Project Overview
This project implements a virtual memory management system that combines segmentation and paging, featuring:
- Segmented memory with multiple segment types (Code, Data, Stack, Heap)
- Paged memory management with 256-byte pages
- Translation Lookaside Buffer (TLB) for fast address translation
- LRU page replacement algorithm
- Protection bits and access control
- Comprehensive statistics tracking

## Compilation Instructions

### Use the Makefile

```bash
make
```

## Run the simulator

### Basic Execution
```bash
./memory_simulator
```