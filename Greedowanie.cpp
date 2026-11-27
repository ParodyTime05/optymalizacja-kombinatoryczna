#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <iomanip>
#include <chrono>
#include <fstream>
#include <string>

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

vector<Dane> WczytajPlik(const string& nazwa_pliku, int& pojemnosc_tira) {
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

// =========================================================================
// Sekcja algorytmu zachłannego (Nearest Neighbor z kryterium czasowym)
// =========================================================================

double ObliczOdleglosc(const Dane& a, const Dane& b) {
    double dx = a.x_coordinate - b.x_coordinate;
    double dy = a.y_coordinate - b.y_coordinate;
    return sqrt(dx * dx + dy * dy);
}

// Struktura przechowująca kompletne rozwiązanie do zapisu w pliku
struct Rozwiazanie {
    bool dopuszczalne = true;
    double calkowity_koszt = 0.0;
    vector<vector<int>> trasy; // Każda trasa zawiera numery klientów (bez 0 na początku i końcu)
};

Rozwiazanie AlgorytmZachlanny(const vector<Dane>& lista_danych, int pojemnosc_tira) {
    Rozwiazanie wynik;
    int n = lista_danych.size();
    if (n <= 1) {
        wynik.dopuszczalne = false;
        return wynik;
    }

    // czy każdy klient mieści się w pustym tirze
    // oraz czy da się do niego dojechać i wrócić w oknie czasowym magazynu
    for (int i = 1; i < n; i++) {
        double dojazd = ObliczOdleglosc(lista_danych[0], lista_danych[i]);
        double start_obslugi = max(dojazd, lista_danych[i].e_ready_time);
        double powrot = start_obslugi + lista_danych[i].d_service_time + dojazd;

        if (lista_danych[i].q_demand > pojemnosc_tira ||
            dojazd > lista_danych[i].l_due_date ||
            powrot > lista_danych[0].l_due_date) {
            wynik.dopuszczalne = false;
            return wynik;
        }
    }

    vector<bool> odwiedzony(n, false);
    odwiedzony[0] = true; // Magazyn nie jest klientem do obsłużenia
    int pozostali_klienci = n - 1;

    // dopóki wszyscy nie zostaną obsłużeni
    while (pozostali_klienci > 0) {
        vector<int> aktualna_trasa;
        int aktualny_wierzcholek = 0; // startujemy z magazynu
        double aktualny_czas = 0.0;   // b_0 = 0
        int zajete_miejsce = 0;

        while (true) {
            int najlepszy_kandydat = -1;
            double najlepsza_ocena = 1e18; // Szukamy minimum

            // przeglądamy wszystkich nieodwiedzonych jeszcze klientów
            for (int kandydat = 1; kandydat < n; kandydat++) {
                if (odwiedzony[kandydat]) continue;

                if (zajete_miejsce + lista_danych[kandydat].q_demand > pojemnosc_tira) {
                    continue;
                }

                double czas_przejazdu = ObliczOdleglosc(lista_danych[aktualny_wierzcholek], lista_danych[kandydat]);
                double czas_przyjazdu = aktualny_czas + czas_przejazdu;

                if (czas_przyjazdu > lista_danych[kandydat].l_due_date) {
                    continue; // spóźnienie - kandydat niedopuszczalny
                }

                double start_rozladunku = max(czas_przyjazdu, lista_danych[kandydat].e_ready_time);
                double koniec_rozladunku = start_rozladunku + lista_danych[kandydat].d_service_time;

                double powrot_do_bazy = ObliczOdleglosc(lista_danych[kandydat], lista_danych[0]);
                if (koniec_rozladunku + powrot_do_bazy > lista_danych[0].l_due_date) {
                    continue;
                }

                double czas_czekania = max(0.0, lista_danych[kandydat].e_ready_time - czas_przyjazdu);
                double pilnosc = lista_danych[kandydat].l_due_date - czas_przyjazdu;
                double ocena = 0.5 * czas_przejazdu + 0.3 * czas_czekania + 0.2 * pilnosc;

                if (ocena < najlepsza_ocena) {
                    najlepsza_ocena = ocena;
                    najlepszy_kandydat = kandydat;
                }
            }

            // jeśli nie da się już nikogo dopisać do tej ciężarówki, wracamy do magazynu
            if (najlepszy_kandydat == -1) {
                break;
            }

            double czas_przejazdu = ObliczOdleglosc(lista_danych[aktualny_wierzcholek], lista_danych[najlepszy_kandydat]);
            double czas_przyjazdu = aktualny_czas + czas_przejazdu;
            double start_rozladunku = max(czas_przyjazdu, lista_danych[najlepszy_kandydat].e_ready_time);

            aktualny_czas = start_rozladunku + lista_danych[najlepszy_kandydat].d_service_time;
            zajete_miejsce += lista_danych[najlepszy_kandydat].q_demand;
            aktualny_wierzcholek = najlepszy_kandydat;

            odwiedzony[najlepszy_kandydat] = true;
            pozostali_klienci--;
            aktualna_trasa.push_back(lista_danych[najlepszy_kandydat].i_customer_nr);
        }

        // Zakończenie marszruty: powrót do magazynu i doliczenie jego kosztu
        // Zgodnie z treścią: koszt trasy to suma przejazdów, rozładunków i czekania (= całkowity czas powrotu do bazy)
        double powrot_do_bazy = ObliczOdleglosc(lista_danych[aktualny_wierzcholek], lista_danych[0]);
        double koszt_tej_trasy = aktualny_czas + powrot_do_bazy;

        wynik.calkowity_koszt += koszt_tej_trasy;
        wynik.trasy.push_back(aktualna_trasa);
    }

    return wynik;
}

void ZapiszRozwiazanie(const string& nazwa_pliku_wyjsciowego, const Rozwiazanie& rozwiazanie) {
    ofstream wyjscie(nazwa_pliku_wyjsciowego);
    if (!wyjscie.is_open()) {
        cout << "BLAD: Nie udalo sie utworzyc pliku wyjsciowego " << nazwa_pliku_wyjsciowego << endl;
        exit(1);
    }

    if (!rozwiazanie.dopuszczalne || rozwiazanie.trasy.empty()) {
        wyjscie << -1 << "\n";
        wyjscie.close();
        return;
    }

    wyjscie << rozwiazanie.trasy.size() << " " 
            << fixed << setprecision(6) << rozwiazanie.calkowity_koszt << "\n";

    // kolejne trasy bez wierzchołka początkowego i końcowego (magazynu)
    for (size_t i = 0; i < rozwiazanie.trasy.size(); i++) {
        for (size_t j = 0; j < rozwiazanie.trasy[i].size(); j++) {
            wyjscie << rozwiazanie.trasy[i][j];
            if (j + 1 < rozwiazanie.trasy[i].size()) {
                wyjscie << " ";
            }
        }
        wyjscie << "\n";
    }

    wyjscie.close(); 
}

int main() {
    auto start_czasu = chrono::high_resolution_clock::now();

    string plik_wejsciowy = "m2kvrptw-0.txt";
    string plik_wyjsciowy = "wynik_zachlanny.txt";
    int miejsce_w_tirze = 0;

    vector<Dane> lista_danych = WczytajPlik(plik_wejsciowy, miejsce_w_tirze);
    if (lista_danych.empty()) {
        cout << "BLAD: Brak danych w pliku wejsciowym." << endl;
        return 1;
    }

    Rozwiazanie rozwiazanie = AlgorytmZachlanny(lista_danych, miejsce_w_tirze);
    ZapiszRozwiazanie(plik_wyjsciowy, rozwiazanie);

    auto koniec_czasu = chrono::high_resolution_clock::now();
    chrono::duration<double, milli> czas_trwania = koniec_czasu - start_czasu;

    if (!rozwiazanie.dopuszczalne) {
        cout << "Brak dopuszczalnego rozwiazania (-1 zapisano do pliku)." << endl;
    } else {
        cout << "Znaleziono rozwiazanie dopuszczalne!" << endl;
        cout << "Liczba tras: " << rozwiazanie.trasy.size() << endl;
        cout << "Calkowity koszt: " << fixed << setprecision(6) << rozwiazanie.calkowity_koszt << endl;
        cout << "Zapisano wynik do pliku: " << plik_wyjsciowy << endl;
    }
    cout << "Czas wykonania: " << fixed << setprecision(3) << czas_trwania.count() << " ms" << endl;

    return 0;
}#include <iostream>
#include <vector>
#include <cmath>
#include <algorithm>
#include <iomanip>
#include <chrono>
#include <fstream>
#include <string>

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

struct Pozycja {
    double x_pos;
    double y_pos;
};

double RouteMath(double d, Pozycja nasz, Pozycja kolej) {
    double x_suma = (nasz.x_pos - kolej.x_pos)*(nasz.x_pos - kolej.x_pos);
    double y_suma = (nasz.y_pos - kolej.y_pos)*(nasz.y_pos - kolej.y_pos);
    d = sqrt(x_suma + y_suma);
    return d;
}


int main() {
    printf("Why so greedy?\n");
    struct Dane lista_danych[] = {
        {0, 0, 0, 0, 0, 300, 0},
        {1, 0, 10, 10, 10, 10, 10},
        {2, 0, 20, 10, 20, 120, 10},
        {3, 0, 30, 10, 30, 180, 10},
        {4, 0, 40, 10, 40, 400, 10}
    };
    int ilosc_punkow = (sizeof(lista_danych) / sizeof(lista_danych[0]))-1;
    struct Pozycja  baza_pozycja ={lista_danych[0].x_coordinate,lista_danych[0].y_coordinate};
    double maks_chciwosci[ilosc_punkow];


    for (int i = 1; i <= ilosc_punkow; i++) {
        struct Pozycja  kolejna_pozycja ={lista_danych[i].x_coordinate,lista_danych[i].y_coordinate};
        double droga = 0.0;
        droga = RouteMath(droga, baza_pozycja, kolejna_pozycja);
        maks_chciwosci[i-1] = droga;
    }
    printf("\n%f",*min_element(maks_chciwosci, maks_chciwosci+ilosc_punkow));
}
