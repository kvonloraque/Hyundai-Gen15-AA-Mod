# Instalacja krok po kroku

**Eksperyment, na własną odpowiedzialność. Tylko radio GEN15 z wersją systemu 8.2.5, 8.2.6 lub 8.2.7. Tylko na postoju.**

Przeczytaj całość, zanim zaczniesz. Na komputerze zajmie to około 15 minut, w aucie 10–15. Nie musisz niczego rozpakowywać, programować ani szukać haseł do plików: robią to programy z paczki.

**Przygotuj:** komputer z Windows i internetem, pendrive (FAT32), telefon z **Androidem 11 lub nowszym** i kabel USB do przesyłania danych, najlepiej dwa różne na próbę.

| Krok | Gdzie | Co |
|---|---|---|
| 1 | auto | sprawdzasz wersję radia, w razie potrzeby robisz oficjalną aktualizację |
| 2 | komputer | `Przygotuj.bat` zapisuje pendrive |
| 3 | telefon | instalujesz aplikację i włączasz jedną opcję |
| 4 | auto | wchodzisz do Windows CE |
| 5 | auto | uruchamiasz instalator |
| 6 | auto | podłączasz telefon i naciskasz MAP |

## 1. Sprawdź wersję radia

W ustawieniach radia otwórz ekran informacji o systemie i odczytaj pozycję **„Wersja systemu”** (np. 8.2.6). Sam numer to tylko wskazówka: instalator nie patrzy na niego, tylko sprawdza pliki radia i przy niezgodności niczego nie zmienia.

**Nie pomyl dwóch numerów.** Na tym samym ekranie jest „Wersja firmware”, np. 5.6.7_VF_WA. To coś innego: ten sam numer mają radia z różnymi wersjami systemu, więc nic nie mówi o zgodności. Litery VF w tym numerze są normalne.

- **8.2.6:** sprawdzona w aucie. Przejdź do kroku 2.
- **8.2.7:** pliki, od których zależy program, są takie same jak w 8.2.6. Działa u kilku użytkowników (m.in. i40 z 2012 r. i i30 z 2016 r.). Możesz przejść do kroku 2.
- **8.2.5** (najnowsza np. dla Kii Rio i Sorento): oprogramowanie radia jest takie samo jak w 8.2.6, różni się tylko nawigacja, którą program i tak zastępuje. Działa u użytkowników (i40 z 2011, 2012 i 2013 r.). Możesz przejść do kroku 2.
- **8.2.3:** jeden użytkownik zgłasza, że działa (i40 z 2013 r.).
- **Inna wersja 8.x:** możesz spróbować, instalator sam sprawdzi zgodność. Jeśli odmówi, zrób oficjalną, darmową aktualizację programem Navigation Updater ze strony [Hyundai](https://update.hyundai.com/EU/EN/home) lub [Kia](https://update.kia.com/EU/EN/home). Zapisze ona w radiu także plik, z którego instalator odtworzy dekoder obrazu. **Niczego z tej aktualizacji nie musisz wyciągać sam.** Jeden użytkownik przeszedł tak z 8.2.2 na 8.2.7 i program u niego działa. Aktualizacja może trwać ponad godzinę (u jednej osoby 80 minut), więc zadbaj o akumulator: włączony silnik (tylko na zewnątrz, nie w garażu) albo podłączony prostownik.
- **Wersja 7.x lub starsza:** nikt nie zgłosił jeszcze, że na niej działa. Najpierw zrób oficjalną aktualizację, jak wyżej.
- **„Wersja systemu” innego rodzaju** (np. zaczynająca się od `ST.`, `VF` lub `EUR`): to inne radio. Program na nim nie zadziała.

<a id="certyfikat"></a>
## 2. Przygotuj pendrive na komputerze

1. Pobierz plik `AndroidAuto-i40-v….zip` z zakładki [**Releases**](https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/releases/latest) i rozpakuj go w całości (prawy przycisk → Wyodrębnij wszystkie). Nie pobieraj „Code → Download ZIP” ani „Source code”: tam jest sam kod, bez gotowych programów, i `Przygotuj.bat` stamtąd nie zadziała.
2. Włóż pendrive i kliknij dwa razy `Przygotuj.bat`. Windows może ostrzec, że plik pochodzi z internetu.
3. Program otworzy stronę z jednym brakującym plikiem. Na stronie, nad kodem po prawej, kliknij ikonę **strzałki w dół** (Download raw file). Okno programu samo znajdzie pobrany plik.
4. Potwierdź pendrive. Na końcu pojawi się „Gotowe”, a na pendrivie będzie folder `AndroidAuto`. Innych plików program nie usuwa.

**Skąd ten dodatkowy plik?** Android Auto łączy się tylko z radiem, które przedstawi certyfikat wystawiony dla urządzeń samochodowych. Zrobiony samodzielnie odrzuca (sprawdzone). Nie dołączamy go, bo nie należy do nas. Taka para (certyfikat i klucz) znajduje się w publicznym kodzie otwartego projektu [aasdk](https://github.com/f1xpl/aasdk), w pliku `Cryptor.cpp`. To, czy możesz jej użyć, oceniasz sam. Możesz też wskazać własne pliki PEM lub DER (przycisk „Mam już plik”).

Nikomu nie dawaj gotowego folderu z pendrive'a: jest w nim ten certyfikat z kluczem.

## 3. Przygotuj telefon

Na Androidzie 10 i starszym Google wyłączyło Android Auto: telefon pokaże „Ten telefon nie obsługuje już Androida Auto”.

1. Przenieś na telefon i zainstaluj aplikację `PrzekaznikAA` (plik `.apk` jest w ZIP-ie i na pendrivie). Telefon zapyta o zgodę na instalację spoza sklepu.
2. Otwórz aplikację **Przekaźnik AA** i naciśnij pierwszy przycisk. Otworzą się ustawienia Android Auto.
3. Na dole stuknij kilka razy w **Wersja**, aż włączy się tryb programisty.
4. Menu ⋮ → **Włącz serwer radioodtwarzacza** (w innych wersjach: „Uruchom serwer jednostki głównej”, „Start head unit server”). **Po każdym restarcie telefonu trzeba to powtórzyć.**
5. Wyłącz oszczędzanie baterii dla dwóch aplikacji: **Przekaźnik AA** i **Android Auto**. Inaczej telefon może je zamknąć w czasie jazdy, zwłaszcza przy zgaszonym ekranie. Zwykle: Ustawienia → Aplikacje → wybrana aplikacja → **Bateria** → **Bez ograniczeń**. Nazwy zależą od telefonu:
   - **Xiaomi, Redmi, POCO:** włącz też **Autostart** dla Przekaźnika AA.
   - **Samsung:** sprawdź, czy aplikacji nie ma na liście uśpionych (Ustawienia → Bateria → Limity użycia w tle).

<a id="windows-ce"></a>
## 4. Wejdź do Windows CE w radiu

Auto stoi, silnik może pracować. Menu serwisowe jest w wersjach 8.2.6 i 8.2.7 tym samym programem, więc wejście powinno być takie samo. W aucie sprawdzone było na 8.2.6.

1. Naciśnij przycisk **⚙ (SETUP)** pod ekranem.
2. Dotknij po kolei niewidocznych pól na samym dole ekranu: **prawe, środkowe, lewe, środkowe, prawe, prawe**. Cyfry na rysunku to kolejność dotknięć.

   ![Kolejność pól na dole ekranu ustawień](img/setup-areas.png)

3. Pojawi się napis **Testmode Enabled (Engineering)**. Dotknij **OK**. Jeśli go nie ma, wyjdź z ustawień (np. RADIO), wejdź ponownie i powtórz spokojnie całą kolejność.
4. Wpisz kod **654281** i dotknij **OK**.
5. Dotknij **System** w prawym dolnym rogu, a potem naciśnij pięć razy przycisk **∨ (strzałka w dół)** pod ekranem. Zobaczysz stronę z napisem **Test** i wieloma przyciskami.
6. Dotknij **Go Out** (czwarty rząd od góry, czwarty przycisk). Po chwili pojawi się pulpit **Windows Embedded CE 6.0**.

![Sześć kroków od ustawień do Windows CE](img/windows-ce-steps.jpg)

*Na zdjęciach widać zmieniony wygląd ekranów. U Ciebie będą granatowe, układ jest ten sam.*

**Niczego innego w menu serwisowym nie zmieniaj.** Do normalnej pracy radia wrócisz przez restart (krok 5.4).

Po instalacji ta procedura nie jest już potrzebna: do Windows CE wejdziesz z menu programu pod przyciskiem MAP.

## 5. Zainstaluj w radiu

1. Włóż pendrive do gniazda USB i dotknij dwa razy **My Device** na pulpicie. Po kilku sekundach pojawi się tam nowy folder: to pendrive. Otwórz go.
2. Wejdź do folderu `AndroidAuto` i uruchom `NavInstall.exe`.
3. Na pytania odpowiadaj **TAK**. Na końcu musi być `RESULT: OK`. Przy `RESULT: NOT DONE` nie rób nic więcej, tylko przeczytaj powód (opisy niżej).
4. Wyjmij pendrive i zrestartuj radio: przytrzymaj **EJECT**, a potem naciśnij i przekręć **pokrętło głośności**. Możesz też wyłączyć zapłon i odczekać kilka minut.

Instalator najpierw sprawdza wersję radia i na innej niczego nie zmienia. Potem kopiuje swoje pliki, odtwarza dekoder obrazu z pliku, który jest już w radiu, i podmienia program nawigacji (`eXpedi_CE.exe`). Oryginał zostaje jako `eXpedi_CE.orig.exe`. Oprogramowania układowego (firmware) nie zapisuje.

## 6. Pierwsze uruchomienie

1. Podłącz odblokowany telefon kablem i naciśnij **MAP**.
2. Telefon zapyta, czy otworzyć Przekaźnik AA: wybierz **zawsze**. Potem aplikacja włącza się sama i działa w tle, bez otwierania okna. Widać tylko powiadomienie, a jego dotknięcie otwiera ekran stanu. Ekran telefonu możesz wygasić.
3. Dla muzyki ustaw w radiu źródło **muzyka Bluetooth**. Komunikaty nawigacji słychać nad każdym źródłem.

| Co | Jak |
|---|---|
| Pokaż Android Auto | MAP |
| Wróć do radia | RADIO, MEDIA itd. |
| Menu programu | przytrzymaj nieruchomo lewy górny róg przez 2 sekundy |
| Język napisów | Menu → „English” / „Polski” |
| Zegar radia z telefonu | Menu → „Czas z telefonu” (domyślnie wyłączone) |
| Płynność obrazu | Menu → „Kl/s: 30” / „Kl/s: 60” (klatki na sekundę) (zostaw 30, na tym radiu jest płynniej) |
| Jasność ekranu radia | Menu → „Jasnosc: fabr.”; kolejne naciśnięcia: 70, 50, 30, 15% i „max” (100%) (działa na wszystkich ekranach radia; po restarcie radia wraca jasność fabryczna) |
| Windows CE | Menu → „Windows CE (go out)” |
| Raport do zgłoszenia | Menu → „Zakoncz AA i wyslij raporty” (telefon: `Pobrane/HyundaiRaporty`) |

**Czas z telefonu** jest dla radia, które samo nie ustawia zegara, np. przez uszkodzony GPS. Domyślnie opcja jest wyłączona i program zegara nie rusza. Po włączeniu ustawia go przy każdym połączeniu z telefonem. Strefy czasowej nie zmienia: jeśli zegar różni się o pełne godziny, popraw ją w ustawieniach radia.

Przyciski **Ruch** i **Nawigacja** w ustawieniach radia przestają działać, bo otwierały fabryczną nawigację. To normalne.

## Opcjonalnie: inny wygląd ekranów radia

Gdy Android Auto już działa, możesz zmienić tła i kolory fabrycznych ekranów. Pliki są na pendrivie w folderze `AndroidAuto\Skorki`, a opis w [WYGLAD.md](WYGLAD.md).

## Gdy coś nie działa

- **Rozłącza się, długo się łączy albo obraz i dźwięk się przycinają:** najpierw zmień kabel. To najczęstsza przyczyna: kilku użytkownikom pomogła sama jego wymiana, a jedna osoba sprawdziła pięć kabli i dobrze działał tylko jeden. To, że telefon się ładuje, nie znaczy, że kabel jest dobry. Kabel z magnetyczną końcówką też potrafi zrywać połączenie. Jeśli rwie się tylko muzyka, głównie gdy mapa się przesuwa, to znane ograniczenie ([#7](https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/issues/7), [#10](https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/issues/10)). Gdy inny kabel nie pomaga, załóż zgłoszenie z raportem.
- **„Podlacz telefon”, a telefon jest podłączony:** odepnij go, odblokuj i podłącz ponownie. Jeśli to nie pomoże, spróbuj innego kabla, bo niektóre tylko ładują.
- **Długo „Lacze...”:** włącz w Android Auto serwer radioodtwarzacza (punkt 3.4). Jeśli jest włączony, zatrzymaj go i włącz ponownie, bo potrafi się zawiesić.
- **Nie słychać muzyki:** wybierz źródło muzyka Bluetooth.
- **Obraz stoi, radio nie reaguje:** zrestartuj radio jak w punkcie 5.4.
- **Telefon rozłącza się po zgaszeniu ekranu:** wyłącz oszczędzanie baterii dla Przekaźnika AA i Android Auto (punkt 3.5).
- **`Program radia Lisa.exe jest inny niz w sprawdzonej wersji`** (w starszych wersjach instalatora: `This is NOT a GEN15 radio with firmware 8.2.6`): oprogramowanie Twojego radia nie jest zgodne. Niczego nie zmieniono. Jeśli masz wersję starszą niż najnowsza dla Twojego auta, zrób oficjalną aktualizację i spróbuj ponownie. Wyślij `NavInstall-report.txt` w zgłoszeniu.
- **`Nie znaleziono dekodera obrazu w radiu`:** w radiu nie ma pliku, który zostawia oficjalna aktualizacja. Zrób aktualizację programem Navigation Updater, a potem uruchom instalator jeszcze raz. Niczego nie trzeba rozpakowywać.
- **`Przygotuj.bat` pisze, że nie ma folderu `pliki`** (dawniej: `Cannot find path …\tools\prepare\pliki`): masz kod źródłowy zamiast paczki. Pobierz `AndroidAuto-i40-v….zip` z [Releases](https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/releases/latest).
- **`Przygotuj.bat` nie widzi pobranego pliku:** sprawdź, czy przeglądarka zapisała `Cryptor.cpp` w folderze Pobrane, albo użyj przycisku „Mam już plik, wskażę go”.

## Aktualizacja radia po instalacji

Oficjalna aktualizacja usuwa ten program. Jeśli masz zmieniony wygląd, najpierw wybierz **Tlo → Fabryczny**. Kolejność: `NavRestore.exe` → aktualizacja → instalacja od kroku 4.

## Odinstalowanie

Jeśli masz zmieniony wygląd ekranów, najpierw wybierz w menu **Tlo → Fabryczny** i zrestartuj radio. `NavRestore.exe` nie przywraca grafik, a ich kopia leży w folderze `HyundaiNav`.

W Windows CE uruchom `AndroidAuto\NavRestore.exe` (kopia jest w radiu: `\Storage Card\HyundaiNav\NavRestore.exe`), potwierdź i zrestartuj radio. Wraca oryginalna nawigacja. Foldery `\Storage Card\Hyundai1xx` i `\Storage Card\HyundaiNav` możesz potem usunąć, ale dopiero gdy ekrany mają znowu fabryczny wygląd.
