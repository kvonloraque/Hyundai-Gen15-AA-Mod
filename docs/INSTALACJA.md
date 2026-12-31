# Instalacja krok po kroku (wersja 0.8)

**Eksperyment, na własną odpowiedzialność. Tylko radio GEN15 z wersją systemu 8.2.5, 8.2.6 lub 8.2.7. Tylko na postoju.**

Przeczytaj całość, zanim zaczniesz. Na komputerze zajmie to około 10 minut, w aucie 10–15. Nie musisz niczego rozpakowywać, programować ani szukać haseł do plików: robią to programy z paczki.

**Przygotuj:** komputer z Windows i internetem, pendrive (FAT32), telefon i kabel USB do przesyłania danych, najlepiej dwa różne na próbę. **W telefonie nie trzeba nic instalować.**

| Krok | Gdzie | Co |
|---|---|---|
| 1 | auto | sprawdzasz wersję radia, w razie potrzeby robisz oficjalną aktualizację |
| 2 | komputer | `Przygotuj.bat` zapisuje pendrive |
| 3 | auto | wchodzisz do Windows CE |
| 4 | auto | uruchamiasz instalator |
| 5 | auto | podłączasz telefon |

Masz już wersję 0.7.x? Zobacz [Aktualizacja z 0.7.x](#aktualizacja).

## 1. Sprawdź wersję radia

W ustawieniach radia otwórz ekran informacji o systemie i odczytaj pozycję **„Wersja systemu”** (np. 8.2.6). Sam numer to tylko wskazówka: instalator nie patrzy na niego, tylko sprawdza pliki radia i przy niezgodności niczego nie zmienia.

**Nie pomyl dwóch numerów.** Na tym samym ekranie jest „Wersja firmware”, np. 5.6.7_VF_WA. To coś innego: ten sam numer mają radia z różnymi wersjami systemu, więc nic nie mówi o zgodności. Litery VF w tym numerze są normalne.

- **8.2.6:** sprawdzona w aucie. Przejdź do kroku 2.
- **8.2.7:** pliki, od których zależy program, są takie same jak w 8.2.6. Poprzednie wersje programu działają na niej u kilku użytkowników (m.in. i40 z 2012 r. i i30 z 2016 r.). Możesz przejść do kroku 2.
- **8.2.5** (najnowsza np. dla Kii Rio i Sorento): oprogramowanie radia jest takie samo jak w 8.2.6, różni się tylko nawigacja, którą program i tak zastępuje. Poprzednie wersje programu działają na niej u użytkowników (i40 z 2011, 2012 i 2013 r.). Możesz przejść do kroku 2.
- **8.2.3:** jeden użytkownik zgłasza, że działa (i40 z 2013 r.).
- **Inna wersja 8.x:** możesz spróbować, instalator sam sprawdzi zgodność. Jeśli odmówi, zrób oficjalną, darmową aktualizację programem Navigation Updater ze strony [Hyundai](https://update.hyundai.com/EU/EN/home) lub [Kia](https://update.kia.com/EU/EN/home). Zapisze ona w radiu także plik, z którego instalator odtworzy dekoder obrazu. **Niczego z tej aktualizacji nie musisz wyciągać sam.** Jeden użytkownik przeszedł tak z 8.2.2 na 8.2.7 i program u niego działa. Aktualizacja może trwać ponad godzinę (u jednej osoby 80 minut), więc zadbaj o akumulator: włączony silnik (tylko na zewnątrz, nie w garażu) albo podłączony prostownik.
- **Wersja 7.x lub starsza:** nikt nie zgłosił jeszcze, że na niej działa. Najpierw zrób oficjalną aktualizację, jak wyżej.
- **„Wersja systemu” innego rodzaju** (np. zaczynająca się od `ST.`, `VF` lub `EUR`): to inne radio. Program na nim nie zadziała.

<a id="certyfikat"></a>
## 2. Przygotuj pendrive na komputerze

1. Pobierz plik `AndroidAuto-CarPlay-i40-v….zip` z zakładki [**Releases**](https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/releases) i rozpakuj go w całości (prawy przycisk → Wyodrębnij wszystkie). Nie pobieraj „Code → Download ZIP” ani „Source code”: tam jest sam kod, bez gotowych programów, i `Przygotuj.bat` stamtąd nie zadziała.
2. Włóż pendrive i kliknij dwa razy `Przygotuj.bat`. Windows może ostrzec, że plik pochodzi z internetu.
3. Program otworzy stronę z jednym brakującym plikiem. Na stronie, nad kodem po prawej, kliknij ikonę **strzałki w dół** (Download raw file). Okno programu samo znajdzie pobrany plik.
4. Potwierdź pendrive. Na końcu pojawi się „Gotowe”, a na pendrivie będzie folder `AndroidAuto`. Innych plików program nie usuwa.
5. **Zanim wyjmiesz pendrive, wybierz w Windows „Wysuń”.** Inaczej pliki mogą być niedokończone. Instalator w radiu to sprawdza i przy uszkodzonej paczce niczego nie zmienia.

**Skąd ten dodatkowy plik?** Android Auto łączy się tylko z radiem, które przedstawi certyfikat wystawiony dla urządzeń samochodowych. Zrobiony samodzielnie odrzuca (sprawdzone). Nie dołączamy go, bo nie należy do nas. Taka para (certyfikat i klucz) znajduje się w publicznym kodzie otwartego projektu [aasdk](https://github.com/f1xpl/aasdk), w pliku `Cryptor.cpp`. To, czy możesz jej użyć, oceniasz sam. Możesz też wskazać własne pliki PEM lub DER (przycisk „Mam już plik”). CarPlay tego pliku nie potrzebuje, korzysta z układu Apple, który jest w radiu.

Nikomu nie dawaj gotowego folderu z pendrive'a: jest w nim ten certyfikat z kluczem.

<a id="windows-ce"></a>
## 3. Wejdź do Windows CE w radiu

Auto stoi, silnik może pracować. **Zrestartuj radio i nie naciskaj MAP ani NAV**, bo pliki programu byłyby wtedy w użyciu. Menu serwisowe jest w wersjach 8.2.6 i 8.2.7 tym samym programem, więc wejście powinno być takie samo. W aucie sprawdzone było na 8.2.6.

1. Naciśnij przycisk **⚙ (SETUP)** pod ekranem.
2. Dotknij po kolei niewidocznych pól na samym dole ekranu: **prawe, środkowe, lewe, środkowe, prawe, prawe**. Cyfry na rysunku to kolejność dotknięć.

   ![Kolejność pól na dole ekranu ustawień](img/setup-areas.png)

3. Pojawi się napis **Testmode Enabled (Engineering)**. Dotknij **OK**. Jeśli go nie ma, wyjdź z ustawień (np. RADIO), wejdź ponownie i powtórz spokojnie całą kolejność.
4. Wpisz kod **654281** i dotknij **OK**.
5. Dotknij **System** w prawym dolnym rogu, a potem naciśnij pięć razy przycisk **∨ (strzałka w dół)** pod ekranem. Zobaczysz stronę z napisem **Test** i wieloma przyciskami.
6. Dotknij **Go Out** (czwarty rząd od góry, czwarty przycisk). Po chwili pojawi się pulpit **Windows Embedded CE 6.0**.

![Sześć kroków od ustawień do Windows CE](img/windows-ce-steps.jpg)

*Na zdjęciach widać zmieniony wygląd ekranów. U Ciebie będą granatowe, układ jest ten sam.*

**Niczego innego w menu serwisowym nie zmieniaj.** Do normalnej pracy radia wrócisz przez restart (krok 4.4).

## 4. Zainstaluj w radiu

1. Włóż pendrive do gniazda USB i dotknij dwa razy **My Device** na pulpicie. Po kilku sekundach pojawi się tam nowy folder: to pendrive. Otwórz go.
2. Wejdź do folderu `AndroidAuto` i uruchom `NavInstall.exe`. Instaluje on wszystko naraz: Android Auto, CarPlay i nowe ekrany.
3. W pytaniu na górze ma być „Wersja 0.8”. Odpowiedz **TAK**. Na końcu musi być `RESULT: OK`. Przy `RESULT: NOT DONE` nie rób nic więcej, tylko przeczytaj powód (opisy niżej).
4. Wyjmij pendrive i zrestartuj radio: przytrzymaj **EJECT**, a potem naciśnij i przekręć **pokrętło głośności**. Możesz też wyłączyć zapłon i odczekać kilka minut.

Instalator najpierw sprawdza radio i paczkę, a przy niezgodności niczego nie zmienia. Potem kopiuje swoje pliki, odtwarza dekoder obrazu z pliku, który jest już w radiu, próbuje uruchomić programy i dopiero na końcu podmienia program nawigacji (`eXpedi_CE.exe`). Oryginał zostaje jako `eXpedi_CE.orig.exe`. Oprogramowania układowego (firmware) nie zapisuje.

`RESULT: PARTLY - WITHOUT CarPlay` znaczy, że Android Auto jest zainstalowane, a program CarPlay nie wystartował w tym radiu.

## 5. Pierwsze uruchomienie

Naciśnij **NAV**. Zobaczysz ekran główny programu.

![Ekran główny, dźwięk i ustawienia](img/menu.jpg)

**Android**
1. Odblokuj telefon i podłącz go kablem. **Odblokowany ekran jest ważny:** z zablokowanym telefon może się nie połączyć.
2. Gdy telefon zapyta o Android Auto, zezwól. Obraz pokaże się sam.

**iPhone**
1. Odblokuj iPhone'a i podłącz go kablem.
2. Kliknij **Zaufaj** i wpisz kod. Tylko za pierwszym razem: radio zapamiętuje do 4 telefonów. Gdy telefon zapyta o CarPlay, zezwól.

Muzykę z telefonu słychać, gdy radio ma źródło **muzyka Bluetooth**. Program przełącza je sam, gdy naciśniesz „graj” na ekranie telefonu. Komunikaty nawigacji słychać przy każdym źródle.

| Co | Jak |
|---|---|
| Ekran główny | przycisk **NAV** albo przytrzymaj 2 sekundy lewy górny róg obrazu |
| Obraz telefonu | przycisk **MAP** albo dotknięcie karty telefonu na ekranie głównym |
| Wróć do radia | RADIO, MEDIA itd. albo kafel Radio; telefon gra dalej |
| Asystent Google albo Siri | przycisk głosu na kierownicy (gdy telefon jest podłączony kablem) |
| Zakończ połączenie | „Zakoncz” na karcie telefonu; Androida trzeba potem odłączyć i podłączyć, iPhone'a łączy ponownie MAP |
| Co gra i jak głośno | kafel **Dzwiek** |
| Jasność na dzień, noc i kamerę cofania | Ustawienia → **Jasnosc ekranu** |
| Zegar radia z telefonu | Ustawienia → **Czas z telefonu** (domyślnie wyłączony) |
| Język napisów | Ustawienia → **Jezyk / Language** |
| Płynność obrazu, Windows CE | Ustawienia → **Zaawansowane** |

**Dźwięk.** Gra jedno źródło, to włączone ostatnio. Telefon na Bluetooth milknie, gdy zagra telefon z kabla. **Miks** pozwala grać kilku naraz. Ten sam telefon może mieć obraz po kablu, a muzykę przez Bluetooth: wybierz Dźwięk → Bluetooth i podłącz telefon jeszcze raz.

**Czas z telefonu** jest dla radia, które samo nie ustawia zegara, np. przez uszkodzony GPS. Domyślnie opcja jest wyłączona i program zegara nie rusza. Strefy czasowej nie zmienia: jeśli zegar różni się o pełne godziny, popraw ją w ustawieniach radia.

**Noc.** Mapa Android Auto robi się ciemna razem z ekranami radia. W telefonie tryb dzień/noc dla map musi być ustawiony na automatyczny. W i40 o nocy decyduje czujnik światła, a nie przełącznik świateł.

Przyciski **Ruch** i **Nawigacja** w ustawieniach radia przestają działać, bo otwierały fabryczną nawigację. To normalne. Dopóki CarPlay jest zainstalowany, nie działa też fabryczne odtwarzanie muzyki z iPhone'a po kablu (iPod).

## Opcjonalnie: dodatki

- **Odtwarzacz Muzyka i usuwanie fabrycznych map:** osobny instalator `AndroidAuto\Dodatki\DodatkiInstall.exe`, opis w [DODATKI.md](DODATKI.md).
- **Inny wygląd ekranów radia:** folder `AndroidAuto\Skorki`, opis w [WYGLAD.md](WYGLAD.md).

<a id="aktualizacja"></a>
## Aktualizacja z 0.7.x

1. Przygotuj pendrive od nowa programem `Przygotuj.bat` z tej wersji.
2. Zrestartuj radio, nie naciskaj MAP ani NAV i wejdź do Windows CE (krok 3).
3. Uruchom `AndroidAuto\NavInstall.exe`, a jeśli używasz wyglądów, potem także `AndroidAuto\Skorki\TloInstall.exe`. Zrestartuj radio.
4. Gdy Android Auto działa, możesz odinstalować z telefonu aplikację **Przekaźnik AA** i wyłączyć serwer radioodtwarzacza. Nie są już potrzebne.

**Powrót do 0.7.2**, gdyby Android Auto z Twoim telefonem nie działało: uruchom `NavRestore.exe` **z wersji 0.8** (jest też w radiu: `\Storage Card\HyundaiNav\NavRestore.exe`), zrestartuj radio i zainstaluj 0.7.2. Starszy `NavRestore.exe` i `NavInstall.exe` nie rozpoznają nowego programu: napiszą to i nic nie zmienią. Daj nam znać w zgłoszeniu, jaki to telefon.

## Gdy coś nie działa

- **Rozłącza się, długo się łączy albo obraz się przycina:** najpierw zmień kabel. To najczęstsza przyczyna: kilku użytkownikom pomogła sama jego wymiana, a jedna osoba sprawdziła pięć kabli i dobrze działał tylko jeden. To, że telefon się ładuje, nie znaczy, że kabel jest dobry. Kabel z magnetyczną końcówką też potrafi zrywać połączenie.
- **„Podlacz telefon”, a telefon jest podłączony:** odepnij go, odblokuj i podłącz ponownie. Jeśli to nie pomoże, spróbuj innego kabla, bo niektóre tylko ładują.
- **Telefon z włączonym debugowaniem USB** łączy się tylko odblokowany. Odblokuj go przed podłączeniem albo wyłącz debugowanie.
- **„Nie udalo sie polaczyc”:** odłącz telefon i podłącz ponownie.
- **Nie słychać muzyki:** wybierz źródło muzyka Bluetooth i sprawdź na ekranie **Dzwiek**, czy suwak tego telefonu nie stoi na 0%. W Spotify sprawdź też, na jakim urządzeniu gra: z tym samym kontem na dwóch telefonach muzyka może lecieć z tego drugiego. Gdy iPhone wysyła samą ciszę, np. bez internetu, ekran **Dzwiek** to napisze.
- **CarPlay przycina się:** zostaw w Zaawansowanych obraz 640. Obraz CarPlay rozkodowuje procesor radia, więc jest wolniejszy niż Android Auto.
- **„To radio nie ma ukladu Apple”:** CarPlay na tym radiu nie zadziała, Android Auto tak.
- **Obraz stoi albo jest czarny:** przejdź na inny ekran radia i wróć przyciskiem MAP. Jeśli to nie pomoże, zrestartuj radio jak w punkcie 4.4.
- **„Paczka na pendrivie jest uszkodzona”:** radio jest nietknięte. Rozpakuj ZIP jeszcze raz, uruchom `Przygotuj.bat` i wysuń pendrive przed wyjęciem.
- **„Brak certyfikatu na pendrivie”:** pendrive nie był przygotowany programem `Przygotuj.bat`.
- **`Program radia Lisa.exe jest inny niz w sprawdzonej wersji`:** oprogramowanie Twojego radia nie jest zgodne. Niczego nie zmieniono. Jeśli masz wersję starszą niż najnowsza dla Twojego auta, zrób oficjalną aktualizację i spróbuj ponownie.
- **`Nie znaleziono dekodera obrazu w radiu`:** w radiu nie ma pliku, który zostawia oficjalna aktualizacja. Zrób aktualizację programem Navigation Updater, a potem uruchom instalator jeszcze raz.
- **`Przygotuj.bat` pisze, że nie ma folderu `pliki`:** masz kod źródłowy zamiast paczki. Pobierz ZIP z [Releases](https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/releases).
- **`Przygotuj.bat` nie widzi pobranego pliku:** sprawdź, czy przeglądarka zapisała `Cryptor.cpp` w folderze Pobrane, albo użyj przycisku „Mam już plik, wskażę go”.

<a id="raporty"></a>
## Raporty do zgłoszenia

Odłącz telefon i włóż przygotowany pendrive do działającego radia na około 15 sekund (po naciśnięciu NAV albo MAP od włączenia radia). W folderze `AndroidAuto\Raporty` pojawią się raporty Android Auto, CarPlay i programu. Do zgłoszenia dołącz tylko pliki z tego folderu i przejrzyj je wcześniej: jest w nich m.in. nazwa, którą telefon z Androidem przedstawia się radiu. Kluczy, numerów i adresów w nich nie ma. **Całego folderu `AndroidAuto` nie wysyłaj**, bo leży w nim certyfikat z kluczem.

## Aktualizacja radia po instalacji

Oficjalna aktualizacja usuwa ten program. Jeśli masz zmieniony wygląd, najpierw wybierz **Ustawienia → Wyglad ekranow → Fabryczny**. Kolejność: `NavRestore.exe` → aktualizacja → instalacja od kroku 3.

## Odinstalowanie

Jeśli masz zmieniony wygląd ekranów, najpierw wybierz **Ustawienia → Wyglad ekranow → Fabryczny** i zrestartuj radio. `NavRestore.exe` nie przywraca grafik, a ich kopia leży w folderze `HyundaiNav`.

- **Wszystko:** w Windows CE uruchom `AndroidAuto\NavRestore.exe` (kopia jest w radiu: `\Storage Card\HyundaiNav\NavRestore.exe`), potwierdź i zrestartuj radio. Wraca oryginalna nawigacja. Foldery `\Storage Card\Hyundai1xx`, `\Storage Card\HyundaiCP` i `\Storage Card\HyundaiNav` możesz potem usunąć, ale dopiero gdy ekrany mają znowu fabryczny wygląd.
- **Tylko CarPlay:** `AndroidAuto\CarPlayUsun.exe`. Usuwa też zapamiętane iPhone'y.

**Przed sprzedażą auta** uruchom `CarPlayUsun.exe`. W radiu leży klucz, którym iPhone zaufał temu radiu (`para.bin`), i ma do niego dostęp każdy, kto umie odczytać pliki radia. W iPhonie możesz dodatkowo wyczyścić zaufane komputery: Ustawienia → Ogólne → Przenieś lub wyzeruj → Wyzeruj → Wyzeruj położenie i prywatność.
