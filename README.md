# Modelowanie i predykcja efektów indywidualnych zajęć edukacyjnych

Raport połówkowy z kursu Metody analizy i eksploracji danych, Politechnika Wrocławska, semestr zimowy 2026/2027. Autorzy zgodnie z dotychczasowym raportem zespołu — Julia Budziszewska, Stanisław Krupa i Natalia Polańska.

## Repozytorium

Paczka jest przeznaczona do prywatnego repozytorium zespołu. Zawiera dane z rzeczywistych zajęć oraz numery albumu autorów w raporcie. Po rozpakowaniu umieść zawartość katalogu `MAiED` w katalogu głównym repozytorium.

## Odtworzenie analizy

Wymagany jest kompilator z obsługą C++20. Program korzysta z biblioteki standardowej. Polecenia wykonaj z katalogu, w którym znajduje się `analiza.cpp`.

Linux lub macOS (GCC albo Clang z obsługą kalendarza C++20):

```sh
c++ -std=c++20 -O2 -Wall -Wextra -Wpedantic analiza.cpp -o analiza
./analiza dane/baza_lekcji.csv wyniki
```

Windows (PowerShell i aktualny MinGW-w64 z `g++` w PATH):

```powershell
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic analiza.cpp -o analiza.exe
if ($LASTEXITCODE -eq 0) { .\analiza.exe dane/baza_lekcji.csv wyniki }
```

Program odczytuje autorski eksport bazy lekcji w UTF-8. Pola rozdziela średnik, a liczby dziesiętne można zapisywać z przecinkiem lub kropką. Dane wynikowe w CSV mają separator przecinkowy i kropkę dziesiętną. Program porównuje odstępy z datami w pełnym eksporcie, dlatego do odtworzenia wyników należy użyć kompletnej załączonej tabeli. Błędne rekordy sygnalizuje kodem zakończenia różnym od zera. Przy powtórnym uruchomieniu na innej wersji wejścia stosuj nowy katalog wyników.

## Raport

W Overleaf zaimportuj plik źródłowy raportu oraz oba pliki wykresów z katalogu `wyniki`, zachowując ich ścieżki. Wybierz **XeLaTeX** i ustaw `Raport_polowkowy_MAiED.tex` jako plik główny. Lokalnie uruchom `xelatex Raport_polowkowy_MAiED.tex` dwukrotnie. Dwa wykresy w folderze `wyniki` są generowane przez program C++. Raport dotyczy załączonej wersji danych. Po zmianie danych trzeba zaktualizować w tekście liczby i interpretację.

## Zawartość

- `dane/baza_lekcji.csv` — autorski eksport, 1161 lekcji, 24 kolumny. Ankiety są poza zakresem analizy połówkowej.
- `analiza.cpp` — audyt, rozkłady, korelacje, walidacja grupowa, regresja grzbietowa i porównanie wariantów z samooceną oraz bez niej.
- `wyniki/` — audyt, statystyki, liczebności, korelacje, miary predykcji i wykresy.
- `Raport_polowkowy_MAiED.tex` i PDF — raport oraz załączniki w formie gotowej do przeglądu.

Materiały kursu (slajd 13) wymagają na etap połówkowy sprawozdania i kodu źródłowego. Termin według slajdu 6 to 13 grudnia 2026 r. Materiały kursu przewidują też konsultację zespołową na tym etapie.
