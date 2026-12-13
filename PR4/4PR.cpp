// Практическая работа № 4. Работа с разделяемыми ресурсами (OpenMP).
// Масловков Савелий, группа КИ24-07Б. Вариант 2-1-2-1-1.
//
// Входные данные: N — размер массива, k — число потоков,
// g — число интервалов. Значения массива случайные, из [-1, 1].
// 1. Вывести элементы с чётными индексами (0, 2, 4, ...).
//    Для каждого указать номер потока, индекс и значение. Вывод на экран или в screen.txt.
// 2. Занести элементы с |a[i]| < 0.5 в один односвязный список.
// 3. Вставлять каждый элемент сразу на своё место по убыванию значения.
// 4. Во время вставки вычислять минимум элементов списка.
// 5. В том же цикле строить гистограмму исходных значений на [-1, 1].
//
// Список и гистограмму вывести на экран или в файл по запросу.
// Реализовать два режима с замером времени. В параллельном режиме один parallel for.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <vector>
#include <omp.h>

using namespace std;

struct Node {
    double value;
    Node* next;
};

void insert_sorted(Node*& head, Node* node, double& minimum)
{
    Node* previous = nullptr;
    Node* current = head;
    while (current != nullptr && current->value > node->value) {
        previous = current;
        current = current->next;
    }

    node->next = current;
    if (previous == nullptr)
        head = node;
    else
        previous->next = node;

    if (node->value < minimum)
        minimum = node->value;
}

int histogram_bin(double value, const vector<double>& edges)
{
    // Ищем первую внутреннюю границу правее значения. Число пройденных
    // границ — индекс интервала. Правая граница 1 входит в последний интервал.
    auto first = edges.begin() + 1;
    return static_cast<int>(upper_bound(first, edges.end() - 1, value) - first);
}

void format_element(char (&line)[128], int thread, int index, double value)
{
    snprintf(line, sizeof(line), "Thread %d, a[%d] = %.17g\n", thread, index, value);
}

void run_sequential(const vector<double>& a, vector<Node>& nodes, Node*& head,
                    double& minimum, const vector<double>& edges, vector<int>& hist,
                    ostream& out)
{
    const int N = static_cast<int>(a.size());
    for (int i = 0; i < N; ++i) {
        double value = a[i];
        if (i % 2 == 0) {
            char line[128];
            format_element(line, 0, i, value);
            out << line;
        }

        if (abs(value) < 0.5) {
            nodes[i].value = value;
            insert_sorted(head, &nodes[i], minimum);
        }

        ++hist[histogram_bin(value, edges)];
    }
}

void run_parallel(const vector<double>& a, vector<Node>& nodes, Node*& head,
                  double& minimum, const vector<double>& edges, vector<int>& hist,
                  ostream& out, int k)
{
    const int N = static_cast<int>(a.size());
    #pragma omp parallel for num_threads(k) schedule(static)
    for (int i = 0; i < N; ++i) {
        double value = a[i]; // Исходный массив общий, потоки только читают его.
        if (i % 2 == 0) {
            char line[128];
            format_element(line, omp_get_thread_num(), i, value);
            // Защищаем запись готовой строки в общий поток вывода.
            #pragma omp critical(screen_output)
            {
                out << line;
            }
        }

        if (abs(value) < 0.5) {
            nodes[i].value = value; // У каждой итерации свой узел.
            // Поиск позиции, вставка и обновление минимума защищены вместе.
            #pragma omp critical(sorted_list)
            {
                insert_sorted(head, &nodes[i], minimum);
            }
        }

        int bin = histogram_bin(value, edges);
        // Несколько потоков могут увеличивать один и тот же счётчик.
        #pragma omp atomic
        ++hist[bin];
    }
}

void print_list(const Node* head, ostream& out)
{
    out << setprecision(17) << "List (descending):\n";
    if (head == nullptr)
        out << "List is empty.\n";
    for (const Node* node = head; node != nullptr; node = node->next)
        out << node->value << '\n';
}

void print_histogram(const vector<double>& edges, const vector<int>& hist, ostream& out)
{
    out << setprecision(10) << "Histogram:\n";
    const int g = static_cast<int>(hist.size());
    for (int bin = 0; bin < g; ++bin) {
        char right_bracket = (bin == g - 1) ? ']' : ')';
        out << '[' << edges[bin] << ", " << edges[bin + 1] << right_bracket
            << " = " << hist[bin] << '\n';
    }
}

bool open_output(ofstream& file, int destination, const char* filename)
{
    if (destination != 2)
        return true;
    file.open(filename);
    if (file)
        return true;
    cerr << "Cannot open " << filename << '\n';
    return false;
}

int main()
{
    int mode, N, g;
    cout << "Mode (1 sequential, 2 parallel): ";
    if (!(cin >> mode) || (mode != 1 && mode != 2))
        return 1;
    cout << "N (array size) and g (histogram intervals): ";
    if (!(cin >> N >> g) || N < 1 || g < 1)
        return 1;

    int k = 1;
    if (mode == 2) {
        cout << "k (threads): ";
        if (!(cin >> k) || k < 1)
            return 1;
        omp_set_dynamic(0);
    }

    int screen_destination;
    cout << "Even indices (1 console, 2 screen.txt): ";
    if (!(cin >> screen_destination) || (screen_destination != 1 && screen_destination != 2))
        return 1;

    ofstream screen_file;
    if (!open_output(screen_file, screen_destination, "screen.txt"))
        return 1;
    ostream& screen = (screen_destination == 2) ? screen_file : cout;

    // Фиксированное зерно даёт один и тот же массив в обоих режимах.
    mt19937 generator(2026);
    uniform_real_distribution<double> distribution(-1.0, 1.0);
    vector<double> a(N);
    for (double& value : a)
        value = distribution(generator);

    vector<Node> nodes(N); // Узлы выделяем заранее. Список строится при вставке.
    Node* head = nullptr;
    double minimum = 1.0;
    vector<int> hist(g, 0);
    vector<double> edges(hist.size() + 1);
    for (int bin = 0; bin < g; ++bin)
        edges[bin] = -1.0 + 2.0 * bin / g;
    edges[g] = 1.0;

    // Замер включает обработку массива и вывод пункта 1 в обоих режимах.
    double start = omp_get_wtime();
    if (mode == 1)
        run_sequential(a, nodes, head, minimum, edges, hist, screen);
    else
        run_parallel(a, nodes, head, minimum, edges, hist, screen, k);
    screen.flush();
    double seconds = omp_get_wtime() - start;

    cout << "Time: " << fixed << setprecision(6) << seconds << " s\n";
    cout << defaultfloat << setprecision(17);
    if (head != nullptr)
        cout << "List minimum: " << minimum << '\n';
    else
        cout << "List minimum: list is empty.\n";

    int list_destination, hist_destination;
    cout << "List (0 skip, 1 console, 2 list.txt): ";
    if (!(cin >> list_destination) || list_destination < 0 || list_destination > 2)
        return 1;
    cout << "Histogram (0 skip, 1 console, 2 histogram.txt): ";
    if (!(cin >> hist_destination) || hist_destination < 0 || hist_destination > 2)
        return 1;

    ofstream list_file, hist_file;
    if (!open_output(list_file, list_destination, "list.txt") ||
        !open_output(hist_file, hist_destination, "histogram.txt"))
        return 1;
    if (list_destination != 0) {
        ostream& out = (list_destination == 2) ? list_file : cout;
        print_list(head, out);
    }
    if (hist_destination != 0) {
        ostream& out = (hist_destination == 2) ? hist_file : cout;
        print_histogram(edges, hist, out);
    }
    return 0;
}
