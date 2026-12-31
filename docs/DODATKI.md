# Dodatki: odtwarzacz Muzyka i usuwanie fabrycznych map

Nieobowiązkowe. Android Auto i CarPlay działają tak samo bez nich. Oba dodatki ma jeden instalator, a o każdy pyta osobno, więc możesz wziąć tylko jeden.

**Eksperyment, na własną odpowiedzialność.** Sprawdzone w jednym aucie (Hyundai i40 z 2013 r., wersja 8.2.6).

## Instalacja

1. Najpierw musi działać zwykła instalacja ([INSTALACJA.md](INSTALACJA.md)).
2. Zrestartuj radio, nie naciskaj MAP ani NAV i wejdź do Windows CE ([opis](INSTALACJA.md#windows-ce)).
3. Uruchom z pendrive'a `AndroidAuto\Dodatki\DodatkiInstall.exe`.
4. Odpowiedz na pytanie o odtwarzacz (1 z 2), a potem o mapy. **Nie** niczego nie zmienia.
5. Na końcu musi być `RESULT: OK`. Zrestartuj radio.

## Odtwarzacz Muzyka

Odtwarza pliki MP3 z karty radia, bez telefonu. Na ekranie głównym (NAV) pojawi się kafel **Muzyka**.

![Ekran główny z odtwarzaczem](img/home-music.jpg)

- foldery, kolejka, losowo, powtarzanie, przewijanie, okładki
- pamięta utwór i miejsce, w którym skończył
- polskie litery w tytułach, także w starych opisach MP3
- gra przez źródło **muzyka Bluetooth** radia i sam je włącza

**Jak wgrać muzykę**

1. Na pendrivie utwórz folder `Muzyka` i skopiuj do niego foldery z plikami MP3.
   Możesz też użyć programu z paczki: `Muzyka na pendrive\Przygotuj_muzyke.bat`. Kopiuje wybrany folder i pomija to, co już jest. Pliki FLAC, M4A i OGG zamienia na MP3, jeśli masz program ffmpeg.
2. Włóż pendrive do radia i otwórz **Muzyka**.
3. Wybierz **Kopiuj nowa muzyke z pendrive'a na karte**. Kopiowane są tylko nowe pliki, ok. 2 MB na sekundę (100 utworów to kilka minut). Można też grać prosto z pendrive'a.

Z fabrycznymi mapami na karcie jest ok. 0,6 GB wolnego miejsca, bez map ok. 5 GB (zmierzone w jednym aucie).

Odtwarzacz można ukryć w Ustawieniach (**Odtwarzacz Muzyka**) albo usunąć: uruchom `DodatkiInstall.exe` jeszcze raz i odpowiedz **Tak** na pytanie o usunięcie. Twoja muzyka zostaje.

## Usuwanie fabrycznych map

Po instalacji fabryczna nawigacja i tak nie działa, a jej mapy zajmują ok. 4,7 GB. Możesz zwolnić to miejsce na muzykę. Robi się to w dwóch krokach, żebyś mógł się rozmyślić:

1. **Próba bez map.** Mapy zostają tylko wyłączone, nic nie jest kasowane. Zrestartuj radio i pojeździj: sprawdź radio, Bluetooth, telefon, Android Auto, CarPlay i kamerę cofania.
2. **Uruchom `DodatkiInstall.exe` drugi raz.** Teraz wybierasz: **Tak** = usuń na zawsze (program zapyta jeszcze raz), **Nie** = włącz mapy z powrotem, **Anuluj** = zostaw wyłączone.

> ⚠️ **Skasowanych map nie da się odzyskać z radia.** Wracają tylko z oficjalnej aktualizacji (pendrive z programu Navigation Updater). Zanim skasujesz, miej taki pendrive albo pewność, że go zrobisz.
>
> Aktualizacja map formatuje tę kartę, więc **skasuje też muzykę**, którą na nią wgrasz.
>
> Bez map fabryczna nawigacja nie poprowadzi, także po przywróceniu jej programem `NavRestore.exe`. `NavRestore.exe` o tym ostrzega.

Lista usuwanych plików zostaje na pendrivie w folderze `AndroidAuto\Dodatki`: `MapyRadia-spis.txt`.
