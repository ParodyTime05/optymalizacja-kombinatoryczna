#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <chrono>
#include <fstream>
#include <string>
#include <cstdio>
#include <numeric>
#include <cstdint>

using namespace std;

//Dane dla naszego zadania
struct Dane {
    int i_customer_nr;
    double x_coordinate;
    double y_coordinate;
    int q_demand;
    double e_ready_time;
    double l_due_date;
    double d_service_time;
};

//Wybniki trasy
struct WynikiTrasy {
    bool dopuszczalne;
    int liczba_tras;
    double koszt;
};

//Pozycje punktów
struct Pozycja {
    double x_pos;
    double y_pos;
};

vector<Dane> LoadFile(const string& nazwa_pliku, int& pojemnosc_tira) {
    ifstream plik(nazwa_pliku);
    if (!plik.is_open()) {
        cout << "BLAD: Nie udalo sie otworzyc pliku " << nazwa_pliku << endl;
        exit(1);
    }

    string slowo;
    int liczba_ciezarowek_K = 0;

    while (plik >> slowo) {
        if (slowo == "CAPACITY") {
            plik >> liczba_ciezarowek_K >> pojemnosc_tira; //Wczytywanie K i Q
            break;
        }
    }

    while (plik >> slowo) {
        if (slowo == "TIME") {
            getline(plik, slowo); //ZZjada resztę tej linii
            break;
        }
    }

    //Operator >> automatycznie ignoruje puste linie i białe znaki
    vector<Dane> wczytane_dane;
    Dane temp;
    while (plik >> temp.i_customer_nr
                >> temp.x_coordinate
                >> temp.y_coordinate
                >> temp.q_demand
                >> temp.e_ready_time
                >> temp.l_due_date
                >> temp.d_service_time) {
        wczytane_dane.push_back(temp);
    }

    plik.close();
    return wczytane_dane;
}


// Sekcja z Zadaniem

//Droga do kolejnego
inline double RouteMath(double d, struct Pozycja nasz, struct Pozycja kolej) {
    d += hypot(nasz.x_pos - kolej.x_pos, nasz.y_pos - kolej.y_pos);
    return d;
}

bool BetterChecker(const WynikiTrasy &a, const WynikiTrasy &b) {
    if (a.dopuszczalne != b.dopuszczalne) {
        return a.dopuszczalne > b.dopuszczalne;
    }
    if (a.dopuszczalne == false && b.dopuszczalne == false) {
        return false;
    }
    if (a.liczba_tras != b.liczba_tras) {
        return a.liczba_tras < b.liczba_tras;
    }
    return a.koszt < b.koszt;
}


//Sprawdzanie czy jest miejsce
bool Decider(const int miejsce_stale, int &miejsce_tir, int miejsce_pkt) {
    if (miejsce_tir < miejsce_pkt) {
        miejsce_tir = miejsce_stale;
        return true;
    }
    miejsce_tir -= miejsce_pkt;
    return false;
}

//Sprawdzanie punktu
double PointChecker(double droga, double otw2, double zam2, double czk2) {
    //Sprawdzanie zamknięcia
    if (droga>zam2) {
        droga = -1;
        return droga;
    }

    //Sprawdzanie otwarcia
    if (droga<otw2) {
        droga = otw2;
    }
    //Dodanie czekania
    droga += czk2;

    return droga;
}

//Sekcja z Genetycznym algorytmem

//Generowanie genów
void GenerateGenome(vector<int>& wynik, int ilosc_punktow) {
    //Wypełnianie listy numerami od 1 do ilosci punktow
    for (int i = 0; i < ilosc_punktow; i++) {
        wynik[i] = i+1;
    }

    //Mieszanie listy pokolei
    for (int i = 0; i < ilosc_punktow; i++) {
        int grand = rand() % ilosc_punktow;
        swap(wynik[i],wynik[grand]);
    }
}

//Generowanie Populacji czyli listi o danej wielkosci, pełnej list genomów
void GeneratePopulation(vector<vector<int>>& populacja, int wielkosc_populacji, int ile_punktow) {
    for (int i = 0; i < wielkosc_populacji; i++) {
        GenerateGenome(populacja[i], ile_punktow);
    }
}

//Dodanie dwóch dobrych genomów startowych (posortowane po oknach czasowych)
void SeedPopulation(vector<vector<int>>& populacja, int ile_punktow, const vector<Dane>& lista_danych) {
    if (populacja.size() < 2) return;

    //Sortowanie po końcu okna
    iota(populacja[0].begin(), populacja[0].end(), 1);
    sort(populacja[0].begin(), populacja[0].end(), [&](int a, int b) {
        return lista_danych[a].l_due_date < lista_danych[b].l_due_date;
    });

    //Sortowanie po początku okna
    iota(populacja[1].begin(), populacja[1].end(), 1);
    sort(populacja[1].begin(), populacja[1].end(), [&](int a, int b) {
        return lista_danych[a].e_ready_time < lista_danych[b].e_ready_time;
    });
}

//To są warunki naszego zadania
//Teraz tir wraca do bazy także wtedy, gdy spóźniłby się do punktu (nie tylko gdy zabraknie miejsca)
//Opcjonalny wskaźnik trasy dostaje podział genomu na poszczególne trasy
WynikiTrasy Fitness(const vector<int>& gen, int ilosc_punktow, const vector<Dane>& lista_danych, const int miejsce_w_tirze, vector<vector<int>>* trasy = nullptr) {
    struct Pozycja baza_pozycja{lista_danych[0].x_coordinate, lista_danych[0].y_coordinate};
    struct Pozycja nasza_pozycja = baza_pozycja;

    //Trasa jednego z tirów
    double pojedyncza_trasa = 0.0;
    //Trasa całkowita tirów
    double cala_trasa = 0.0;
    int liczba_tras = 1;
    int zmienne_miejsce_w_tirze = miejsce_w_tirze;

    //Punkty aktualnie jadącego tira
    vector<int> aktualna_trasa;
    if (trasy != nullptr) {
        trasy->clear();
    }

    for (int i = 0; i < ilosc_punktow; i++) {
        //Wybieranie punktu z naszego genomu i branie z tego punktu danych
        int wskazywacz = gen[i];
        int ile_towaru = lista_danych[wskazywacz].q_demand;
        if (ile_towaru > miejsce_w_tirze) {
            return {false, 999, 999999999.0};
        }

        struct Pozycja kolejna_pozycja{lista_danych[wskazywacz].x_coordinate, lista_danych[wskazywacz].y_coordinate};
        double godzina_o = lista_danych[wskazywacz].e_ready_time;
        double godzina_z = lista_danych[wskazywacz].l_due_date;
        double ile_czekam = lista_danych[wskazywacz].d_service_time;

        bool jedzie_do_bazy = Decider(miejsce_w_tirze, zmienne_miejsce_w_tirze, ile_towaru);

        if (jedzie_do_bazy == false) {
            //Sprawdzamy punkt "na próbę", dopiero potem zatwierdzamy
            double nowy_czas = RouteMath(pojedyncza_trasa, nasza_pozycja, kolejna_pozycja);
            nowy_czas = PointChecker(nowy_czas, godzina_o, godzina_z, ile_czekam);

            //Po obsłużeniu punktu tir musi jeszcze zdążyć wrócić do bazy
            if (nowy_czas != -1) {
                double powrot = RouteMath(nowy_czas, kolejna_pozycja, baza_pozycja);
                if (powrot > lista_danych[0].l_due_date) {
                    nowy_czas = -1;
                }
            }

            if (nowy_czas == -1) {
                //Spóźnienie, więc zamiast odrzucać wszystko, zaczynamy nową trasę
                jedzie_do_bazy = true;
            }
            else {
                pojedyncza_trasa = nowy_czas;
                nasza_pozycja = kolejna_pozycja;
                aktualna_trasa.push_back(wskazywacz);
            }
        }

        if (jedzie_do_bazy == true) {
            //Jeśli trasa jest pusta, a punkt i tak się nie da obsłużyć, to naprawdę brak rozwiązania
            if (aktualna_trasa.empty()) {
                return {false, 999, 999999999.0};
            }

            //Dodanie 1 kroku, ponieważ tir jedzie do bazy
            i-=1;
            pojedyncza_trasa = RouteMath(pojedyncza_trasa, nasza_pozycja, baza_pozycja);
            cala_trasa += pojedyncza_trasa;
            pojedyncza_trasa = 0;
            nasza_pozycja = baza_pozycja;
            zmienne_miejsce_w_tirze = miejsce_w_tirze;
            liczba_tras++;

            if (trasy != nullptr) {
                trasy->push_back(aktualna_trasa);
            }
            aktualna_trasa.clear();
        }
    }

    //Powrót do bazy
    pojedyncza_trasa = RouteMath(pojedyncza_trasa, nasza_pozycja, baza_pozycja);
    if (pojedyncza_trasa > lista_danych[0].l_due_date) {
        return {false, 999, 999999999.0};
    }
    cala_trasa += pojedyncza_trasa;

    if (trasy != nullptr && !aktualna_trasa.empty()) {
        trasy->push_back(aktualna_trasa);
    }

    return  {true, liczba_tras, cala_trasa};
}

//Wybieranie rodzica do łączenia w parę
//Oceny są policzone raz na pokolenie, więc nie liczymy Fitness od nowa
int PickPair(const vector<WynikiTrasy>& oceny, int ilosc_populacji, const int ile_kandydatow) {
    //Miesznie jak w genomach
    vector<int> wybrani(ilosc_populacji);
    for (int i = 0; i < ilosc_populacji; i++) {
        wybrani[i] = i;
    }

    for (int i = ilosc_populacji-1; i > 0; i--) {
        int j = rand() % (i+1);
        swap(wybrani[i], wybrani[j]);
    }

    //Założenie, że 0 to najlepszy kandydat
    int najlepszy_kandydat = wybrani[0];

    //Sprawdzanie pokolei 4 z losowych punktów
    for (int i = 1; i < ile_kandydatow; i++) {
        int nasz_kandydat = wybrani[i];

        //Ustawianie nowego najlepszgo wyniku
        if (BetterChecker(oceny[nasz_kandydat], oceny[najlepszy_kandydat]) == true) {
            najlepszy_kandydat = nasz_kandydat;
        }
    }
    return najlepszy_kandydat;
}

//Dzielenie par
void CutPair(const vector<int>& rodzic1, const vector<int>& rodzic2, vector<int>& potomek, int ilosc_punktow) {
    //Wybieranie losowego miejsca do dzielenia
    int punkt_dzielenia = rand() % ilosc_punktow;

    //Tablica "czy już użyty" zamiast pętli w pętli (O(n) zamiast O(n^2))
    vector<char> uzyte(ilosc_punktow + 1, 0);

    //Zapełnianie listy potomka wartościami z pierwszego rodzica
    for (int i = 0; i <= punkt_dzielenia; i++) {
        potomek[i] = rodzic1[i];
        uzyte[rodzic1[i]] = 1;
    }
    int index_potomka = punkt_dzielenia+1;

    //Wypełnianie wartości od drugiego rodzica
    for (int i = 0; i < ilosc_punktow; i++) {
        int gen = rodzic2[i];
        //Jeśli się powtarzają omijamy
        if (uzyte[gen] == 0 && index_potomka < ilosc_punktow) {
            potomek[index_potomka] = gen;
            index_potomka++;
        }
    }
}

//Mutacja wyniku
void Mutation(vector<int>& gen, int ilosc_punktow, double szansa_mutacji ) {
    //Losowa liczba z przedziału od 0 do 1
    double los = (double)rand() / (double)RAND_MAX;

    //Podobnie jak w genome tylko są 2 losowe liczby
    if (los < szansa_mutacji) {
        int index1 = rand() % ilosc_punktow;
        int index2 = rand() % ilosc_punktow;

        //Trzy rodzaje mutacji: zamiana, odwrócenie fragmentu, przesunięcie jednego punktu
        int rodzaj = rand() % 3;
        if (rodzaj == 0) {
            swap(gen[index1], gen[index2]);
        }
        else if (rodzaj == 1) {
            if (index1 > index2) swap(index1, index2);
            reverse(gen.begin() + index1, gen.begin() + index2 + 1);
        }
        else {
            int wartosc = gen[index1];
            gen.erase(gen.begin() + index1);
            gen.insert(gen.begin() + index2, wartosc);
        }
    }
}

//Zapis rozwiązania do pliku wyj.txt: w pierwszej linii liczba tras i koszt, potem po jednej trasie w linii
void ZapiszRozwiazanie(const string& nazwa, const WynikiTrasy& wynik, const vector<vector<int>>& trasy) {
    FILE* f = fopen(nazwa.c_str(), "w");
    if (f == nullptr) {
        printf("BLAD: Nie udalo sie zapisac pliku %s\n", nazwa.c_str());
        return;
    }
    if (wynik.dopuszczalne == false) {
        fprintf(f, "-1\n");
    }
    else {
        fprintf(f, "%d %.6f\n", (int)trasy.size(), wynik.koszt);
        for (size_t t = 0; t < trasy.size(); t++) {
            for (size_t k = 0; k < trasy[t].size(); k++) {
                fprintf(f, k == 0 ? "%d" : " %d", trasy[t][k]);
            }
            fprintf(f, "\n");
        }
    }
    fclose(f);
}


int main() {
    //Zaczynanie liczenia czasu
    auto start_czasu = chrono::high_resolution_clock::now();
    srand(time(NULL));

    //Wartości podane
    string nazwa_wejscia = "../m2kvrptw-0.txt";
    string nazwa_wyjscia = "../wynik_gd.txt";
    int miejsce_w_tirze = 0;
    vector<Dane> lista_danych = LoadFile(nazwa_wejscia, miejsce_w_tirze);

    //Ilość punktów które trzeba odwiedzić (pomijamy punkt 0, czyli magazyn)
    int rozmiar_danych = lista_danych.size() - 1; //Dynamiczny rozmiar z wektora

    //Można je zmieniać
    const int ilosc_populacji = 100;
    const int liczba_pokolen = 3000;
    const double szansa_mutacji = 0.5;
    const int licznik_braku_zmian = 150;
    const int ile_kandydatow = 4;
    const double limit_czasu_s = 120.0; //Twardy limit czasu działania w sekundach

    int zmienny_licznik_braku_zmian = 0;
    vector<vector<int>> populacja(ilosc_populacji, vector<int>(rozmiar_danych));
    vector<vector<int>> nowa_populacja(ilosc_populacji, vector<int>(rozmiar_danych));
    vector<int> najlepszy_gen(rozmiar_danych);
    vector<WynikiTrasy> oceny(ilosc_populacji);

    WynikiTrasy najlepszy_wynik_calkowity = {false, 999, 999999999.0f};


    GeneratePopulation(populacja, ilosc_populacji, rozmiar_danych);
    SeedPopulation(populacja, rozmiar_danych, lista_danych);

    //Główna pętla
    for (int pokolenie = 0; pokolenie < liczba_pokolen; pokolenie++) {
        int index_najlepszego = 0;
        WynikiTrasy najlepszy_w_pokoleniu = {false, 999, 999999999.0f};
        bool czy_poprawiono = false;

        //Sprawdzanie czy wynik jest mniejszy od poprzedniego
        for (int i = 0; i < ilosc_populacji; i++) {
            WynikiTrasy wynik = Fitness(populacja[i], rozmiar_danych, lista_danych, miejsce_w_tirze);
            oceny[i] = wynik;

            if (BetterChecker(wynik, najlepszy_w_pokoleniu) == true) {
                najlepszy_w_pokoleniu = wynik;
                index_najlepszego = i;
            }
            if (BetterChecker(wynik, najlepszy_wynik_calkowity) == true) {
                najlepszy_wynik_calkowity = wynik;
                czy_poprawiono = true;
                najlepszy_gen = populacja[i]; //Wektory można kopiować jednym przypisaniem zamiast pętli
            }
        }
        //Przerwa kodu gdy mamy wiele razy tą samą odpowiedź
        if (czy_poprawiono == true) {
            zmienny_licznik_braku_zmian = 0;
        }
        else if (najlepszy_wynik_calkowity.dopuszczalne == true) {
            zmienny_licznik_braku_zmian++;
        }
        if (zmienny_licznik_braku_zmian >= licznik_braku_zmian) {
            printf("Brak poprawy w pokoleniach zatrzymano wczesniej nr: %d\n", pokolenie);
            break;
        }

        //Przerwa gdy skończył się czas
        chrono::duration<double> uplynelo = chrono::high_resolution_clock::now() - start_czasu;
        if (uplynelo.count() > limit_czasu_s) {
            printf("Limit czasu, zatrzymano w pokoleniu nr: %d\n", pokolenie);
            break;
        }

        //Elitaryzm
        nowa_populacja[0] = populacja[index_najlepszego];

        //Tworzenie nowego pokolenia
        for (int i = 1; i < ilosc_populacji; i++) {
            int index_rodzic1 = PickPair(oceny, ilosc_populacji, ile_kandydatow);
            int index_rodzic2 = PickPair(oceny, ilosc_populacji, ile_kandydatow);
            int sprawdzacz = 0;
            while (index_rodzic1 == index_rodzic2 && sprawdzacz < 9) {
                index_rodzic2 = PickPair(oceny, ilosc_populacji, ile_kandydatow);
                sprawdzacz++;
            }

            CutPair(populacja[index_rodzic1], populacja[index_rodzic2], nowa_populacja[i], rozmiar_danych);
            Mutation(nowa_populacja[i], rozmiar_danych, szansa_mutacji);
        }
        //Nadpisanie populcaji
        populacja = nowa_populacja;
    }


    //Ostateczne drukowanie wyników
    vector<vector<int>> trasy;
    if (najlepszy_wynik_calkowity.dopuszczalne == false) {
        printf("Żadna pojedyncza_trasa nie spelnia okien trasowych\n");
    }
    else {
        //Ten sam Fitness zwraca podział na trasy, więc zapis jest zawsze zgodny z oceną
        Fitness(najlepszy_gen, rozmiar_danych, lista_danych, miejsce_w_tirze, &trasy);

        printf("Liczba tras to: %d\n", najlepszy_wynik_calkowity.liczba_tras);
        printf("Najlepszy koszt(czas) to: %f\n", najlepszy_wynik_calkowity.koszt);
    }
    //Zapis do pliku (trasy są puste, gdy nie ma rozwiązania, wtedy zapisze się -1)
    ZapiszRozwiazanie(nazwa_wyjscia, najlepszy_wynik_calkowity, trasy);

    //Wypisanie czasu który minoł/ą
    auto koniec_czasu = chrono::high_resolution_clock::now();
    chrono::duration<double, milli> czas_trwania =  koniec_czasu - start_czasu;
    printf("Czas wykonania zadania to: %f ms\n",czas_trwania.count());

    return 0;
}