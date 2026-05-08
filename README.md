# Media Scanner

Периодический сканер мультимедийных файлов с выводом в JSON.

## Возможности

- Обход директорий (рекурсивно) для поиска изображений, аудио и видео.
- Запись результата в `~/.media_files` (основной режим).
- Отдача JSON через HTTP `GET /media_files` на порту 1234 (флаг `--http`).
- Настройка периода сканирования (`--interval`) и корневого каталога (`--path`).

## Требования

- Linux
- Компилятор с поддержкой C++17 (g++ >= 8, clang++ >= 7)
- CMake >= 3.10
- Библиотека pthread (обычно предустановлена)

## Сборка

```bash
git clone https://github.com/EremeevTim2004/media_scanner.git
cd media_scanner
mkdir build && cd build
cmake ..
make
```

## Запуск

### Запись в файл (по умолчанию)

```bash
./media_scanner
```

Сканирует домашний каталог каждые 10 секунд, обновляет `~/.media_files`.

### Настройка интервала и пути

```bash
./media_scanner --interval 30 --path /home/user/Music
```

### HTTP‑сервер

```bash
./media_scanner --http --interval 5
```

Откройте в браузере или curl:

```bash
curl http://localhost:1234/media_files
```

Остановка: `Ctrl+C`.

## Структура JSON

```json
{
  "audio": ["track1.mp3", "podcast.wav"],
  "video": ["movie.mpg"],
  "images": ["photo.jpg", "icon.png"]
}
```
