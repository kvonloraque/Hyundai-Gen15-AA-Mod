# Wygląd ekranów radia (opcjonalnie)

Zmienia tła i kolory **fabrycznych ekranów radia**: FM, multimediów, telefonu, ustawień i klimatyzacji. Android Auto działa tak samo z tym dodatkiem i bez niego, więc możesz ten krok pominąć.

![Podgląd pięciu wyglądów](img/looks-preview.jpg)

*Rysunek poglądowy. W radiu układ ekranów i napisy pozostają fabryczne.*

Zdjęcia z samochodu: Zachód słońca (dwa pierwsze), Zorza, Grafit, Święta i Terminal:

![Pięć wyglądów w radiu i40](img/looks-car.jpg)

| Wygląd w menu | Opis | Sprawdzony w aucie |
|---|---|---|
| Zachod slonca | fioletowe niebo, góry i pomarańczowe akcenty | tak |
| Zorza | zorza i turkusowe przyciski | tak |
| Grafit | ciemny grafit z pomarańczowym akcentem | tak |
| Swieta | czerwień, światełka i choinki | tak |
| Terminal | zielony ekran starego komputera, płaskie przyciski | tak |
| Fabryczny | przywraca oryginalne grafiki | tak |

## ⚠️ Zanim zaczniesz

- **Ten dodatek zmienia pliki z grafikami w pamięci radia**, w odróżnieniu od samego Android Auto. Dlatego najpierw robi pełną kopię oryginału z Twojego radia i sprawdza jej sumę kontrolną. Bez dobrej kopii nie zmieni wyglądu.
- To eksperyment, na własną odpowiedzialność. Wyglądy i przywracanie oryginału („Fabryczny”) zostały sprawdzone **w jednym aucie**. Powrót po zaniku zasilania w trakcie zapisu był sprawdzany tylko na komputerze.
- Program działa tylko z grafikami z wersji 8.2.6 i 8.2.7. Przy innych odmówi i niczego nie zmieni.
- Ekrany radia zmienia na razie **tylko w Hyundaiach** (radio z ekranem 7"). W Kii radio używa innych grafik, więc zmieni się tylko tło menu Android Auto, a pliki radia zostaną nietknięte.
- Linii kamery cofania nie zmienia.
- Rób to na postoju, najlepiej z włączonym silnikiem, żeby zasilanie nie zanikło.

## Instalacja

Najpierw musi działać zwykła instalacja ([INSTALACJA.md](INSTALACJA.md)). Pliki wyglądów są już na pendrivie przygotowanym programem `Przygotuj.bat`, w folderze `AndroidAuto\Skorki`.

1. Wejdź do Windows CE: przycisk **NAV** → **Ustawienia** → **Zaawansowane** → **Windows CE (Go Out)**.
2. Otwórz pendrive (**My Device** → folder pendrive'a), a w nim `AndroidAuto`, potem `Skorki`.
3. Uruchom `TloInstall.exe` i odpowiedz **TAK**. Program zapisze pełną kopię oryginalnych grafik (ok. 26 MB) w radiu i na pendrivie, co może potrwać kilka minut. Na końcu musi być `RESULT: OK`.
   Kopia na pendrivie to folder `KopiaGrafikRadia` w głównym katalogu. **Zachowaj go**, najlepiej także na komputerze, ale nie udostępniaj, bo to pliki producenta radia.
4. Wyjmij pendrive i zrestartuj radio: przytrzymaj **EJECT**, a potem naciśnij i przekręć **pokrętło głośności**.

Na razie wygląd się nie zmieni. W Ustawieniach pojawi się tylko nowa karta **Wyglad ekranow**.

## Zmiana wyglądu

1. **NAV** → **Ustawienia** → **Wyglad ekranow**.
2. Wybierz wygląd i potwierdź.
3. Ekrany radia się zamkną i pojawi się postęp zapisu. **Nie wyłączaj zapłonu, aż zobaczysz „Gotowe”.** Trwa to do minuty, a za pierwszym razem dłużej, bo powstaje kopia oryginałów.
4. Zrestartuj radio. Nowy wygląd zobaczysz od pierwszego ekranu.

![Ekrany programu w kolorach wyglądu i wybór wyglądu](img/menu-looks.jpg)

*Ekrany programu też przejmują kolory wybranego wyglądu. Napisy na ekranie są celowo bez polskich znaków.*

## Powrót do oryginału

Na tym samym ekranie wybierz **Fabryczny** i zrestartuj radio. Jeśli plik z grafikami jest uszkodzony albo go brakuje, program odtworzy całość z pełnej kopii.

**Zrób to przed odinstalowaniem całego programu.** `NavRestore.exe` przywraca nawigację, ale grafik nie. Oficjalna aktualizacja radia wgrywa także oryginalne grafiki.

## Gdy coś pójdzie nie tak

- **„Pliki radia sa nienaruszone”:** nic się nie zmieniło. Zrób zdjęcie ekranu z numerem błędu i zrestartuj radio.
- **Zapis został przerwany** (np. zgasło zasilanie): wejdź znowu w **Wyglad ekranow** i wybierz wygląd albo Fabryczny. Program dokończy naprawę.
- **`TloInstall.exe` każe najpierw uruchomić `NavInstall.exe`:** brakuje zwykłej instalacji albo usunęła ją aktualizacja radia.
- **`Wybierz najpierw Fabryczny`:** grafiki są uszkodzone, ale w radiu jest dobra kopia. Wybierz Fabryczny, zrestartuj radio, a potem ustaw wygląd.
- **`Brak miejsca na kopie`:** w pamięci radia nie ma wolnych 26 MB. Wygląd się nie zmieni.
- **Raport z `TloInstall.exe` pokazuje `code 18`:** grafiki w radiu nie są oryginalne i nie ma ich kopii. Jeśli masz folder `KopiaGrafikRadia`, skopiuj go do głównego katalogu pendrive'a i uruchom `TloInstall.exe` jeszcze raz. Bez kopii pomaga oficjalna aktualizacja radia.
- **W Ustawieniach nie ma karty Wyglad ekranow:** uruchom jeszcze raz `TloInstall.exe`.
