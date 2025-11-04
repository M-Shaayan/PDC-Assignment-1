//22i-1664
//22i-1568
//22i-1767

#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char* argv[]) {
    MPI_Init(&argc, &argv);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    if (size < 2) {
        if (rank == 0) {
            printf("Run with at least 2 processes: 1 master + >=1 worker(s)\n");
        }
        MPI_Finalize();
        return 0;
    }

    // Problem parameters
    int N = 5;

    // Workers are ranks 1..size-1
    int num_workers = size - 1;

    // Each process will compute its own chunk size (master gets 0)
    int base = (num_workers > 0) ? N / num_workers : 0;
    int rem  = (num_workers > 0) ? N % num_workers : 0;

    // Determine my receive count (master gets 0)
    int my_count = 0;
    if (rank != 0) {
        int worker_idx = rank - 1; // 0-based among workers
        my_count = base + (worker_idx < rem ? 1 : 0);
    }

    // Master prepares data and scatter metadata
    int *sendbuf = NULL, *recvbuf = NULL, *final = NULL;
    int *sendcounts = NULL, *displs = NULL;

    if (rank == 0) {
        // Input array
        int data[5] = {1, 2, 3, 4, 5};

        // Allocate counts/displacements for all ranks
        sendcounts = (int*)calloc(size, sizeof(int));
        displs     = (int*)calloc(size, sizeof(int));

        // Master gets 0, workers get their chunk sizes
        int offset = 0;
        for (int r = 1; r < size; ++r) {
            int worker_idx = r - 1;
            int count = base + (worker_idx < rem ? 1 : 0);
            sendcounts[r] = count;
            displs[r]     = offset;
            offset       += count;
        }
        // Sanity: offset should be N (or less if more workers than data)
        // Prepare receive buffer for final results
        final = (int*)malloc(N * sizeof(int));

        // Root’s send buffer is the data array
        sendbuf = data;

        // Master’s own recv buffer for scatter is size 0 (NULL is fine)
    }

    // Each rank allocates receive buffer for its chunk (may be 0)
    if (my_count > 0) {
        recvbuf = (int*)malloc(my_count * sizeof(int));
    }

    // Scatter variable-sized chunks (master’s sendcounts/displs used)
    MPI_Scatterv(
        sendbuf, sendcounts, displs, MPI_INT,
        recvbuf, my_count,   MPI_INT,
        0, MPI_COMM_WORLD
    );

    // Workers square their chunk
    if (rank != 0 && my_count > 0) {
        for (int i = 0; i < my_count; ++i) {
            recvbuf[i] = recvbuf[i] * recvbuf[i];
        }
    }

    // Gather squared values back into master’s 'final' array
    MPI_Gatherv(
        recvbuf, my_count,   MPI_INT,
        final,   sendcounts, displs, MPI_INT,
        0, MPI_COMM_WORLD
    );

    // Master prints the final squared array
    if (rank == 0) {
        printf("Final squared array: [");
        for (int i = 0; i < N; ++i) {
            printf("%d%s", final[i], (i == N - 1 ? "" : ", "));
        }
        printf("]\n");
    }

    // Cleanup
    if (recvbuf) free(recvbuf);
    if (rank == 0) {
        free(sendcounts);
        free(displs);
        free(final);
    }

    MPI_Finalize();
    return 0;
}
