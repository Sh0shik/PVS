// ПР5. Вариант 12. Передача строки по цепочке.
// Маслаков Савелий, КИ24-07Б

#include <mpi.h>
#include <iostream>
#include <string>
#include <cstdlib>
#include <ctime>

using namespace std;

int main(int argc, char** argv)
{
    MPI_Init(&argc, &argv);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    // Для цепочки нужны минимум три процесса.
    if (size < 3)
    {
        if (rank == 0)
            cout << "Error: at least 3 processes required." << endl;

        MPI_Finalize();
        return 1;
    }

    if (rank == 0)
    {
        // Мастер генерирует строку из 5–20 случайных букв.
        srand(time(nullptr));
        int n = 5 + rand() % 16;
        string original;
        for (int i = 0; i < n; i++)
            original += 'A' + rand() % 26;

        cout << "Process 0 generated: " << original << endl;
        MPI_Send(original.data(), n, MPI_CHAR, 1, 0, MPI_COMM_WORLD);

        // Принимаем строку от последнего процесса.
        string result(n, ' ');
        MPI_Recv(result.data(), n, MPI_CHAR, size - 1, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);

        cout << "Process 0 received from " << size - 1 << ": " << result << endl;
        cout << (original == result ? "Strings match." : "Strings differ.") << endl;
    }
    else
    {
        // Узнаём длину строки от предыдущего процесса и принимаем её.
        MPI_Status status;
        int n;
        MPI_Probe(rank - 1, 0, MPI_COMM_WORLD, &status);
        MPI_Get_count(&status, MPI_CHAR, &n);

        string message(n, ' ');
        MPI_Recv(message.data(), n, MPI_CHAR, rank - 1, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);

        // Последний процесс возвращает строку мастеру.
        int next = (rank + 1) % size;
        cout << "Process " << rank << " received from " << rank - 1
             << ", sending to " << next << ": " << message << endl;

        MPI_Send(message.data(), n, MPI_CHAR, next, 0, MPI_COMM_WORLD);
    }

    MPI_Finalize();
    return 0;
}
