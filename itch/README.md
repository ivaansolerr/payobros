# Página de itch.io de MayoBros

El editor de tema de itch.io (sin "Custom CSS") solo permite colores, fuente, banner y fondo. Por eso la decoración va en **imágenes** (portada, banner, fondo y paneles ilustrados) y en los ajustes del tema.

| Archivo | Dónde se pone |
|---|---|
| `img/cover.png` (630×500) | *Edit game → Cover image* |
| `img/shot_*.png` (4 capturas, 960×640) | *Edit game → Screenshots* |
| `img/banner.jpg` | *Edit theme → Banner* |
| `img/background.jpg` (2560×1440) | *Edit theme → Background* (Repeat: No repeat, Align: Center, Fixed ✔) |
| `img/panel_controles.png`, `panel_arsenal.png`, `panel_enemigos.png` | Dentro de la descripción (ver abajo) |
| `description.html` | *Edit game → Description* |

## Ajustes de *Edit theme*
BG `#7a3a12` · BG 2 `#f9f3e2` (BG2 Alpha 100) · Text `#2b1a0c` · Link `#0a24b0` · *More options*: **Headers** `#0a24b0`, **Buttons** `#0a24b0` · Font Lato (o la que prefieras), Header font la más gruesa/redondeada que haya.

## Descripción con paneles
1. En *Edit game → Description* pega `description.html` (modo código fuente) o, si no hay, ábrelo en el navegador, copia el texto y pégalo en el editor.
2. Donde aparezca `[[IMAGEN: panel_xxx.png]]`: borra el marcador, pulsa el botón de **insertar imagen** del editor y sube ese archivo de `img/`. Son tres: `panel_controles.png`, `panel_arsenal.png` y `panel_enemigos.png`.
3. Rellena `[ESCRIBE AQUÍ LOS NOMBRES DEL EQUIPO]`.

## Archivos y embed
`dist/MayoBros-web.zip` (☑ played in the browser, 960×640, Fullscreen button) · `dist/MayoBros-windows.zip` (Executable, Windows) · `payobros_1.0_amd64.deb` (Executable, Linux).

## Regenerar imágenes
`python itch/make_assets.py` (portada, banner, fondo) y `python itch/make_panels.py` (paneles). Las capturas `shot_*.png` son capturas reales del juego.
