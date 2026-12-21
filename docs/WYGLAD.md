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

- **Ten dodatek zmienia pliki z grafikami w pamięci radia**, w odróżnieniu od samego Android Auto. Przed pierwszą zmianą robi w radiu kopię oryginałów i sprawdza ją.
- To eksperyment, na własną odpowiedzialność. Wyglądy i przywracanie oryginału („Fabryczny”) zostały sprawdzone **w jednym aucie**. Powrót po zaniku zasilania w trakcie zapisu był sprawdzany tylko na komputerze.
- Program działa tylko z grafikami z wersji 8.2.6 i 8.2.7. Przy innych odmówi i niczego nie zmieni.
- Ekrany radia zmienia na razie **tylko w Hyundaiach** (radio z ekranem 7"). W Kii radio używa innych grafik, więc zmieni się tylko tło menu Android Auto, a pliki radia zostaną nietknięte.
- Linii kamery cofania nie zmienia.
- Rób to na postoju, najlepiej z włączonym silnikiem, żeby zasilanie nie zanikło.

## Instalacja

Najpierw musi działać zwykła instalacja ([INSTALACJA.md](INSTALACJA.md)). Pliki wyglądów są już na pendrivie przygotowanym programem `Przygotuj.bat`, w folderze `AndroidAuto\Skorki`.

1. Wejdź do Windows CE: przycisk **MAP** → przytrzymaj lewy górny róg przez 2 sekundy → „Windows CE (go out)”.
2. Otwórz pendrive (**My Device** → folder pendrive'a), a w nim `AndroidAuto`, potem `Skorki`.
3. Uruchom `TloInstall.exe` i odpowiedz **TAK**. Na końcu musi być `RESULT: OK`.
4. Wyjmij pendrive i zrestartuj radio: przytrzymaj **EJECT**, a potem naciśnij i przekręć **pokrętło głośności**.

Na razie wygląd się nie zmieni. W menu pod MAP pojawi się tylko nowy przycisk **Tlo**.

## Zmiana wyglądu

1. **MAP** → przytrzymaj lewy górny róg przez 2 sekundy → **Tlo**.
2. Wybierz wygląd i potwierdź.
3. Ekrany radia się zamkną i pojawi się postęp zapisu. **Nie wyłączaj zapłonu, aż zobaczysz „Gotowe”.** Trwa to do minuty, a za pierwszym razem dłużej, bo powstaje kopia oryginałów.
4. Zrestartuj radio. Nowy wygląd zobaczysz od pierwszego ekranu.

![Menu programu i wybór wyglądu](img/menu.jpg)

![Menu programu w samochodzie, po polsku i angielsku](img/menu-car.jpg)

*Menu programu też przejmuje kolory wybranego wyglądu. Napisy na ekranie są celowo bez polskich znaków.*

## Powrót do oryginału

W tym samym menu wybierz **Fabryczny** i zrestartuj radio.

**Zrób to przed odinstalowaniem całego programu.** `NavRestore.exe` przywraca nawigację, ale grafik nie. Oficjalna aktualizacja radia wgrywa także oryginalne grafiki.

## Gdy coś pójdzie nie tak

- **„Pliki radia sa nienaruszone”:** nic się nie zmieniło. Zrób zdjęcie ekranu z numerem błędu i zrestartuj radio.
- **Zapis został przerwany** (np. zgasło zasilanie): wejdź znowu w **Tlo** i wybierz wygląd albo Fabryczny. Program dokończy naprawę.
- **`TloInstall.exe` każe najpierw uruchomić `NavInstall.exe`:** brakuje zwykłej instalacji albo usunęła ją aktualizacja radia.
- **Zniknął przycisk Tlo:** ponowne uruchomienie `NavInstall.exe` wgrywa menu bez niego. Uruchom jeszcze raz `TloInstall.exe`.
