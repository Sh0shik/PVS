// Практическая работа №6. Коллективные функции MPI.
// Вариант 12. Новогодняя реклама.
// Каждый процесс должен получить поздравления от всех процессов, включая себя.

#include <mpi.h>
#include <iostream>
#include <cstdio>
#include <cstring>

using namespace std;

const int LEN = 64;        // Размер одного сообщения с запасом под номер и конец строки
using Message = char[LEN];

int main(int argc, char* argv[])
{
    MPI_Init(&argc, &argv);

    int rank, size;
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &size);

    // Каждый процесс формирует свое поздравление.
    Message message = {};
    snprintf(message, LEN, "Happy new year from process %d", rank);

    // Для каждого способа выделяем отдельный массив из size сообщений.
    Message* first = new Message[size]();
    Message* second = new Message[size]();

    // Способ 1. За один вызов каждый процесс получает все сообщения.
    // В first[i] находится сообщение от процесса с номером i.
    MPI_Allgather(message, LEN, MPI_CHAR, first, LEN, MPI_CHAR, MPI_COMM_WORLD);

    // Способ 2. Каждый процесс записывает свое сообщение в строку с номером rank.
    // По очереди процесс i рассылает свою строку всем остальным.
    memcpy(second[rank], message, LEN);
    for (int i = 0; i < size; i++)
        MPI_Bcast(second[i], LEN, MPI_CHAR, i, MPI_COMM_WORLD);

    // Каждый процесс проверяет оба набора, включая свое поздравление.
    int ok = 1;
    for (int i = 0; i < size; i++)
    {
        Message expected;
        snprintf(expected, LEN, "Happy new year from process %d", i);

        if (strcmp(first[i], expected) != 0 || strcmp(second[i], expected) != 0)
            ok = 0;
    }

    // Мастер подсчитывает, сколько процессов успешно прошли проверку.
    int passed = 0;
    MPI_Reduce(&ok, &passed, 1, MPI_INT, MPI_SUM, 0, MPI_COMM_WORLD);

    // Выводит только мастер, чтобы строки разных процессов не перемешивались.
    if (rank == 0)
    {
        cout << "Processes: " << size << "\n";

        cout << "\n1. MPI_Allgather (process 0 received)\n";
        for (int i = 0; i < size; i++)
            cout << first[i] << "\n";

        cout << "\n2. MPI_Bcast (process 0 received)\n";
        for (int i = 0; i < size; i++)
            cout << second[i] << "\n";

        cout << "\nBoth methods passed: " << passed << " of " << size << " processes\n";
        cout << (passed == size ? "Result: OK" : "Result: ERROR") << endl;
    }

    delete[] first;
    delete[] second;
    MPI_Finalize();
    return 0;
}
