# Android Auto i Apple CarPlay na fabrycznym radiu Hyundai (LG GEN15), np. i40 2011–2014

[English version](README.md) · [Instrukcja instalacji](docs/INSTALACJA.md) · [Dodatki](docs/DODATKI.md) · [Wygląd ekranów](docs/WYGLAD.md) · [Jak to działa (EN)](docs/HOW_IT_WORKS.md)

Program, który wyświetla Android Auto albo CarPlay na oryginalnym ekranie radia z nawigacją, przez oryginalne gniazdo USB. Bez wymiany radia, bez dodatkowych urządzeń i **bez aplikacji w telefonie**.

![Android Auto na fabrycznym ekranie Hyundai i40](docs/img/android-auto.jpg)

*Hyundai i40 z 2013 roku, fabryczny ekran.*

![Ekrany programu: główny, dźwięk, ustawienia, jasność](docs/img/menu.jpg)

> **Nowe w 0.8:** CarPlay po kablu, Android Auto bez aplikacji i trybu programisty w telefonie, nowy ekran główny pod przyciskiem NAV, ekran dźwięku i jedno źródło naraz, osobna jasność na dzień, noc i kamerę cofania, ciemna mapa nocą, przycisk głosu na kierownicy, większy zapas muzyki przeciw przycinaniu.

> ## ⚠️ Przeczytaj, zanim cokolwiek zrobisz
> - **To eksperyment, a nie gotowy produkt.** Wszystkie funkcje są eksperymentalne.
> - **Używasz go na własną odpowiedzialność.** Autor nie odpowiada za uszkodzenie radia, auta lub telefonu, utratę danych ani za żadne inne skutki. Nie ma gwarancji, że program zadziała, także na takim samym radiu.
> - **Autor sprawdził go na jednym aucie:** Hyundai i40 z 2013 roku, radio GEN15 z wersją systemu **8.2.6**. Użytkownicy zgłaszają, że poprzednie wersje działają także w innych autach (zobacz [Na jakich autach](#na-jakich-autach)). **CarPlay sprawdził tylko autor.**
> - **Powinien działać także na innych wersjach i modelach, również Kii, jeśli pliki radia, od których zależy, są zgodne.** Program nie patrzy na numer wersji: instalator sprawdza program radia `Lisa.exe` (rozmiar i sumę kontrolną), a sterownik USB sumy kontrolne 91 fragmentów kodu systemu. Porównanie oficjalnych aktualizacji na komputerze pokazało, że tak jest w wersjach **8.2.5** (np. Kia Rio i Sorento) i **8.2.7**. Użytkownicy uruchomili go już na obu, a jeden zgłasza, że działa na **8.2.3**. Przy niezgodnym radiu instalator odmówi i niczego nie zmieni. Nie próbuj tego obchodzić.
> - Aktualizacja radia usuwa program i trzeba go potem zainstalować ponownie.
> - **Instaluj i testuj tylko na postoju.** W czasie jazdy nie obsługuj ekranu.
> - Podmieniana jest fabryczna nawigacja, więc przestaje być dostępna. Jej plik zostaje w radiu i można go przywrócić.

## Co działa

- **Android Auto** na pełnym ekranie, z dotykiem, po kablu, **bez aplikacji i bez trybu programisty** w telefonie
- **CarPlay** na pełnym ekranie, z dotykiem i dźwiękiem, po kablu; radio używa własnego układu Apple i zapamiętuje do 4 iPhone'ów
- NAV otwiera ekran główny programu, MAP obraz telefonu; RADIO, MEDIA i telefon wracają do zwykłych ekranów, a telefon z kabla działa dalej w tle
- muzyka z głośników auta i komunikaty nawigacji nad muzyką
- gra jedno źródło, to włączone ostatnio; drugi telefon na Bluetooth milknie, a jeśli chcesz, gra w miksie
- przycisk głosu na kierownicy uruchamia asystenta telefonu (Asystent Google albo Siri, przez mikrofon radia)
- kamera cofania i rozmowy telefoniczne przejmują ekran jak dotąd
- jasność od 1 do 100%, osobno na dzień, noc i kamerę cofania; nocą mapa Android Auto robi się ciemna
- napisy po polsku i angielsku
- opcjonalnie: ustawianie zegara radia z telefonu, np. przy uszkodzonym GPS (domyślnie wyłączone)
- opcjonalnie: [odtwarzacz MP3 i usuwanie fabrycznych map](docs/DODATKI.md)
- opcjonalnie: [inne tła i kolory](docs/WYGLAD.md) fabrycznych ekranów radia

## Ograniczenia

- **tylko po kablu**, bez połączenia bezprzewodowego
- Android: tylko **Android 11 lub nowszy** (wymaganie Google od listopada 2026); podłączaj odblokowany telefon; po zakończeniu połączenia trzeba go podłączyć od nowa
- CarPlay: obraz rozkodowuje procesor radia, bo dekoder wideo w radiu nie zna formatu, który wysyła iPhone. Licz na ok. 15 klatek na sekundę i trochę mniej ostry obraz (szerokość 640 pikseli, powiększony). Sprawdzony z jednym iPhone'em (iOS 27.2.1). Rozmowy przez CarPlay są niesprawdzone
- dopóki CarPlay jest zainstalowany, nie działa fabryczne odtwarzanie z iPoda i iPhone'a po kablu
- czuć lekkie opóźnienie dotyku; obraz Android Auto ma 30 klatek na sekundę (można wybrać 60, ale na tym radiu jest to mniej płynne)
- w poprzednich wersjach u części osób muzyka rwała się, gdy mapa się przesuwała ([#7](https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/issues/7), [#10](https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/issues/10)). W 0.8 zapas jest dwa razy większy; na komputerze usuwa to przerwy widoczne w raporcie, a w 23-minutowej jeździe autora nic nie zginęło. Przerwy zgłaszano z innymi telefonami, więc przydadzą się wieści od ich właścicieli
- najdłuższa sesja Android Auto bez aplikacji zmierzona przez autora trwała 33 minuty; długie trasy są nadal mało sprawdzone

## Na jakich autach

Oficjalna aktualizacja Hyundai i Kia wgrywa to samo oprogramowanie radia **GEN15** do kilku modeli. Program opiera się właśnie na nim, więc może działać także tam. Autor sprawdził i40; „działa” w tabeli obejmuje też zgłoszenia użytkowników. Reszta to lista do wypróbowania na własną odpowiedzialność.

| Auto | Roczniki | Najnowsza wersja | Stan |
|---|---|---|---|
| **Hyundai i40** | 2011–2014 | 8.2.7 | działa na 8.2.6 (auto z 2013 r.), u użytkowników: 8.2.3 (2013), 8.2.5 (2011, 2012, 2013), 8.2.6 (2013, 2014) i 8.2.7 (2012) |
| **Hyundai i30** | 2011–2017 | 8.2.7 | działa na 8.2.7 (u użytkownika, auto z 2016 r.) |
| Hyundai Veloster | 2011–2017 | 8.2.7 | niesprawdzone |
| Hyundai Santa Fe | 2012–2014 | 8.2.6 | niesprawdzone |
| Hyundai ix35 | 2013–2015 | 8.2.6 | niesprawdzone |
| Hyundai ix35 Fuel Cell | 2013–2018 | 8.2.7 | niesprawdzone |
| Kia Carens | 2012–2016 | 8.2.7 | niesprawdzone |
| Kia Sportage | 2014–2015 | 8.2.7 | niesprawdzone |
| **Kia Ceed** | 2012–2015 | 8.2.6 | działa na 8.2.6 (u użytkowników, auta z 2013, 2014 i 2015 r.); część aut z 2015 r. po liftingu ma inne radio (w ustawieniach jest m.in. kafelek Wi-Fi) i na nim nie zadziała; wygląd jeszcze nie zmienia ekranów Kii |
| Kia Optima | 2011–2015 | 8.2.6 | niesprawdzone |
| Kia Rio | 2012–2014 | 8.2.5 | niesprawdzone; w 8.2.5 oprogramowanie radia jest takie samo jak w 8.2.6 (porównane na komputerze) |
| Kia Sorento | 2012–2014 | 8.2.5 | niesprawdzone; w 8.2.5 oprogramowanie radia jest takie samo jak w 8.2.6 (porównane na komputerze) |

Lista powstała z porównania plików aktualizacji 8.2.7 ze stronami [Hyundai](https://update.hyundai.com/EU/EN/updateNoticeView/software-version) i [Kia](https://update.kia.com/EU/EN/updateNoticeView/software-version) (grudzień 2026). W jednym modelu mogły być montowane różne radia, dlatego instalator sam sprawdza oprogramowanie i przy innym niczego nie zmienia.

Zgłoszenia w tabeli dotyczą wersji 0.7.x. Wersja 0.8 sprawdza te same pliki radia, więc powinna działać na tych samych radiach.

**Nie zadziała** na Hyundai ix20 i innych radiach GEN10 (Gen 1.0) ani na nowszych systemach, np. w i40 z numerem wersji zaczynającym się od `ST.VF` lub `VF`. Jedna oficjalna aktualizacja zawiera oprogramowanie obu radii, GEN10 i GEN15, z tym samym numerem wersji, więc sam numer nie mówi, które radio masz. Pliki GEN10 mają inny główny program i inny sterownik USB, a instalator na takim radiu odmówi.

**Telefony z Androidem**, na których użytkownicy zgłosili działanie wersji 0.7.x: Samsung S24 Ultra, S25 Ultra, S26 i Fold 7, POCO F8 Ultra, Xiaomi Mi 10T Pro (Android 12) oraz Google Pixel 10a (Android 17). Na S24 Ultra i S26 zdarzają się przycięcia, a na POCO F8 Ultra rozłączenia (możliwe, że przez kabel). Autor używa POCO F9 Ultra (Android 16) i jest to na razie jedyny telefon sprawdzony bez aplikacji. Jeśli Android Auto nie połączy się z Twoim, nadal można użyć [0.7.2 z aplikacją](docs/INSTALACJA.md#aktualizacja); napisz wtedy, jaki to telefon.

Masz auto z listy i udało się (albo nie)? Napisz w zgłoszeniu.

## Czego potrzebujesz

1. Auta z fabryczną nawigacją, radiem **GEN15** i wersją systemu **8.2.5**, **8.2.6** lub **8.2.7**; jeden użytkownik zgłasza, że działa też na 8.2.3. W ustawieniach radia, na ekranie informacji o systemie, patrz na **„Wersja systemu”**, a nie na „Wersja firmware”: to inny numer (np. 5.6.7_VF_WA) i nie ma tu znaczenia.
2. Komputera z Windows i pendrive'a (FAT32).
3. iPhone'a albo telefonu z Androidem 11 lub nowszym i **dobrego kabla USB** do przesyłania danych. Kabel to najczęstsza przyczyna rozłączania, wolnego łączenia i przycięć, nawet gdy telefon się przez niego ładuje. Kilku użytkownikom pomogła sama jego wymiana.
4. Około 30 minut.

**Jednego pliku nie możemy dołączyć**, bo nie należy do nas: certyfikatu, którego wymaga Android Auto. `Przygotuj.bat` otworzy stronę publicznego projektu, na której on jest, a po jednym kliknięciu sam go znajdzie ([szczegóły](docs/INSTALACJA.md#certyfikat)). Dekoder obrazu instalator bierze z Twojego radia, więc nie trzeba rozpakowywać żadnych aktualizacji. Instrukcja opisuje też [wejście do Windows CE](docs/INSTALACJA.md#windows-ce).

## Instalacja

Pobierz plik `AndroidAuto-CarPlay-i40-v….zip` z zakładki [**Releases**](https://github.com/kvonloraque/Hyundai-Gen15-AA-Mod/releases) i idź krok po kroku według [instrukcji](docs/INSTALACJA.md). Nie pobieraj „Code → Download ZIP” ani „Source code”: tam jest sam kod, bez gotowych programów.

## Opcjonalnie: wygląd ekranów radia

Osobny dodatek zmienia tła i kolory fabrycznych ekranów (FM, telefon, ustawienia, klimatyzacja). Wygląd wybierasz w Ustawieniach: Zachód słońca, Zorza, Grafit, Święta, Terminal albo Fabryczny.

![Podgląd wyglądów](docs/img/looks-preview.jpg)

![Pięć wyglądów w samochodzie](docs/img/looks-car.jpg)

Dodatek zapisuje zmiany w plikach z grafikami radia, a oryginały zachowuje w kopii. Wyglądy i przywracanie oryginału zostały sprawdzone w jednym aucie. Opis, ostrzeżenia i instalacja: [WYGLAD.md](docs/WYGLAD.md).

## Nie działa? Działa?

Załóż zgłoszenie (Issues) z rocznikiem auta, wersją systemu radia, modelem telefonu i plikiem `NavInstall-report.txt` z pendrive'a. [Raporty z jazdy](docs/INSTALACJA.md#raporty) trafiają na pendrive do `AndroidAuto\Raporty`; przejrzyj je przed wysłaniem. **Nigdy nie wysyłaj plików `hu_cert.der` i `hu_key.der`.**

## Pokrewny projekt

[aaview-ce](https://github.com/TheSecondPath/aaview-ce) uruchamia bezprzewodowe Android Auto w Velosterze z 2014 roku z radiem LG bez nawigacji, za pomocą Raspberry Pi. Korzystaliśmy z jego podejścia do wyświetlania obrazu. Ten projekt jest dla radia z fabryczną nawigacją i nie wymaga dodatkowego urządzenia.

## Wsparcie

Program jest darmowy. Jeśli chcesz, możesz postawić mi kawę (BLIK, karta):

<a href="https://buycoffee.to/kvonloraque"><img src="https://buycoffee.to/static/img/share/share-button-primary--pl.png" width="204" alt="Postaw kawę dla kvonloraque na buycoffee.to"></a>

Z zagranicy wygodniej przez [Ko-fi](https://ko-fi.com/kvonloraque). To dobrowolne wsparcie, a nie zapłata za program. Nie daje prawa do pomocy technicznej ani gwarancji.

## Licencja i zastrzeżenia

Copyright © 2026 kvonloraque. Kod jest na licencji [GPL-3.0](LICENSE), bez żadnej gwarancji. Możesz go używać, zmieniać i rozpowszechniać, ale zachowaj informację o autorze i licencji, zaznacz swoje zmiany i udostępnij ich kod źródłowy na tej samej licencji. Użyte projekty wymienia [NOTICE.md](NOTICE.md).

Projekt hobbystyczny, niezwiązany z firmami Hyundai, Kia, LG, Google ani Apple i przez nie niezatwierdzony. Nazwy i znaki należą do ich właścicieli i służą tylko do opisania zgodności. Repozytorium nie zawiera oprogramowania radia ani cudzych kluczy. Kod powstał z dużym udziałem AI.
