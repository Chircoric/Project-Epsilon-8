# Distribución de Nebulosa

Cómo empaquetar el juego para publicarlo fuera de Steam (itch.io o GitHub Releases), qué comprobar antes de subirlo y qué hay que decidir para llevarlo a Steam más adelante. Lo marcado como **pendiente de verificar** no se ha comprobado: sale de memoria o de lo que se supone, no de una fuente consultada.

## 1. Generar el paquete

Desde `EpsilonEngine`, con el juego ya compilado (`cmake --build out\build\x64-sdl-release`; ver `docs/pruebas.md`):

```powershell
powershell -ExecutionPolicy Bypass -File tools\empaquetar.ps1
```

Opciones: `-Preset x64-sdl-release` (el de serie) y `-SinZip` para no comprimir. El script **no compila**, no toca el código y no sube nada.

Deja en `out\paquete\` (que está en `.gitignore`):

| Archivo | Qué es |
|---|---|
| `Nebulosa\` | La carpeta lista para jugar |
| `Nebulosa-<versión>-win64.zip` | Esa carpeta comprimida, con la carpeta `Nebulosa` dentro |
| `Nebulosa-<versión>-win64.zip.sha256` | La suma SHA-256 del zip, para ponerla en la página de la versión |

**Versión.** Sale de `vcpkg.json` (`version`, hoy 0.2.0) más el commit actual de git: `0.2.0-fe53765`. Si hay cambios sin confirmar se añade `-modificado` y el script avisa: **para publicar, confirma primero** y empaqueta con el árbol limpio (hoy hay mucho trabajo sin subir: `game/assets/imagenes/`, `puente.gltf`, `Avatar.cpp`, `BridgeDeck.cpp`…; un clon del repositorio todavía no compilaría el mismo juego). No hay etiquetas (`git tag`) todavía; con ellas se podría usar `git describe`. La versión también está en `project(... VERSION 0.2.0)` de `CMakeLists.txt`: hay que subir las dos a la vez.

**Qué lleva** (la última ejecución: 126 archivos, 185,8 MB; el zip, 129 MB):

- `epsilon_game.exe` y cuatro DLL: `SDL3.dll` (vcpkg) y `vcruntime140.dll`, `vcruntime140_1.dll` y `msvcp140.dll` (runtime de Visual C++). El script las averigua con `dumpbin /dependents`, de forma recursiva, y falla si alguna falta; las del sistema (`api-ms-win-crt-*`, `kernel32`, `d3d12`…, 23 en total) no se copian.
- `fonts\`, `modelos\`, `imagenes\`, `audio\ui\` y `audio\musica\`: las mismas carpetas que `CMakeLists.txt` copia junto al ejecutable, de `game\assets`, y solo con las extensiones que el juego lee (`.ttf .gltf .bin .png .wav .txt`). No entran `.blend`, `.blend1`, scripts `.py`, `.sav`, `.pdb`, `.pdf`, capturas de `docs\`, `out\` ni `.vs\`; el script se para si ve alguno. Los fuentes de Blender y los `construir_*.py` están en la carpeta `assets\` de la raíz (517 MB), que no se empaqueta.
- `LICENSE`, `LICENCIAS.md`, `LICENSES\` (AGPL, CC BY-SA y, en `LICENSES\terceros\`, el aviso de copyright de SDL3, Dear ImGui, cgltf y ENet, copiado de vcpkg), las `OFL-*.txt` de las fuentes y los `LICENCIA*.txt` de modelos, imágenes y sonidos, cada uno junto a lo suyo.
- `LEEME.txt` (requisitos, teclas, dónde se guardan las partidas, aviso AGPL con el enlace al código, «en desarrollo») y `diagnostico.bat`.

**Decisiones de empaquetado**

- **Runtime de Visual C++: DLL junto al `.exe` (despliegue local), no `/MT`.** El juego se enlaza con `/MD` (`MultiThreadedDLL`), igual que `SDL3.dll` de vcpkg. Pasar a `/MT` obligaría a cambiar el triplete de vcpkg a `x64-windows-static` o a mezclar runtimes, y a recompilar y reprobar todo, y aun así `SDL3.dll` seguiría pidiendo `vcruntime140.dll`. Copiar tres DLL (0,85 MB) no cambia la compilación ni el código. Las del Universal CRT (`api-ms-win-crt-*`) ya vienen en Windows 10 y 11. Alternativa: pedir al jugador el instalador `VC_redist.x64.exe`; no hace falta.
- **Shaders: van dentro del `.exe`.** Se compilan a DXIL en la construcción (`ps_*.h`, `epsilon.hlsl`) y se incrustan; no hay `.hlsl`, `.cso` ni `dxil.dll` que repartir.
- **Bahnschrift: el juego no la usa.** Solo `SciFiHud` (motor, para `epsilon_window`, un demo) busca `bahnschrift.ttf` en `C:\Windows\Fonts`; `epsilon_game` no lo enlaza, y el script comprueba que ni el `.exe` ni las DLL nombren Bahnschrift. El juego solo carga sus tres fuentes propias de `fonts\`.
- **Rutas:** el juego busca `fonts\`, `modelos\`, `imagenes\`, `audio\ui\` y `audio\musica\` con `SDL_GetBasePath()`, es decir, junto al `.exe`, desde cualquier carpeta de trabajo. Las partidas y `ajustes.txt` van a `%APPDATA%\Epsilon\Nebulosa` (`SDL_GetPrefPath`), no a la carpeta del juego, así que se puede instalar en una carpeta de solo lectura.

## 2. Lista de comprobación antes de publicar

- [ ] **Compilar con el árbol limpio** (todo confirmado), pasar las dos pruebas (`0 fallos`) y empaquetar. Que el nombre del zip no lleve `-modificado`.
- [ ] **Probar en un Windows limpio** (máquina virtual o equipo sin Visual Studio, ni vcpkg, ni las DLL en el `PATH`): descomprimir, abrir, jugar el tutorial, guardar y volver a cargar. Lo hecho hasta ahora: ejecutar el paquete copiado fuera del repositorio con un `PATH` solo de Windows (`epsilon_game.exe --frames 200 --mode 2 --no-tutorial --screenshot paquete.png`): 200 fotogramas presentados con Direct3D 12 y captura correcta. Eso **no** prueba un Windows sin las DLL de Visual C++ (esta máquina las tiene en `System32`) ni sin Direct3D 12; falta la prueba real.
- [ ] **Firmar el `.exe`** (y las DLL propias) con un certificado de firma de código, para SmartScreen y los antivirus. Sin firma, Windows avisa de «editor desconocido» y algunos antivirus lo marcan; el `LEEME.txt` ya lo dice. Opciones y precios: **pendiente de verificar**. Aun firmado, SmartScreen puede tardar en fiarse de un ejecutable nuevo. Conviene probarlo en VirusTotal antes de subirlo.
- [ ] **Aviso AGPL visible**: en la página de la versión (itch.io o GitHub), el enlace al código fuente (<https://github.com/Chircoric/Project-Epsilon-8>) y la licencia; el paquete ya lleva `LICENSE`, `LICENCIAS.md` y `LEEME.txt` con el mismo aviso. Si algún día se sirve una versión modificada como servicio de red (servidor de partidas), la AGPL §13 obliga a ofrecer su código. El juego en sí no muestra todavía la licencia AGPL ni el enlace: la página de Créditos del menú (`CreditsPanel` en `GameHud.cpp`) solo cita las fuentes y su licencia OFL, y firma la programación como «Alumno UNAQ», mientras que la licencia y los avisos del código dicen «Chircoric». Valorar añadir ahí la AGPL y el enlace al código, y que ambos nombres sean coherentes (cambiar los créditos es tocar el juego, así que no se ha hecho).
- [ ] **Marca «Epsilon»**: comprobar que el nombre no choca con una marca registrada en videojuegos o software (OEPM/EUIPO/USPTO y Steam, itch.io y GitHub). Sin comprobar: **pendiente de verificar**.
- [ ] **`Evidencia de originalidad de documentos.pdf` fuera de lo que se publique.** Es un documento personal, está en la raíz de `EpsilonEngine`, **versionado en el repositorio y no está en el `.gitignore`**; el paquete no lo copia, pero **sí estará en el código fuente de GitHub** (y en el zip de código que genera GitHub Releases) mientras esté en el repo. Decidir si se saca del repositorio (y de su historial) o se mueve a otra carpeta. `LICENCIAS.md`, que va en el paquete, lo nombra en «Sin licencia»: quitar esa mención si el PDF sale.
- [ ] **Migración de partidas.** El formato de guardado actual es el **14** (`kSaveVersion` en `SaveGame.h`; el encargo hablaba del 13). Solo se carga la versión actual: una partida de otra versión se rechaza con un mensaje y hay que empezar una misión nueva; no hay migración. Cada versión que cambie el formato rompe las partidas de los jugadores: decir en la página de la versión si el formato cambia, y valorar un aviso en el `LEEME.txt` y el nombre de las versiones. El cooperativo también compara la versión: cliente y servidor tienen que ser iguales.
- [ ] **No hay mando ni inglés todavía.** Decirlo en la página (ya está en el `LEEME.txt`) y en las etiquetas de itch.io/Steam (idioma: español; entrada: teclado y ratón). Tampoco hay instalador ni desinstalador.
- [ ] **Direct3D 12 obligatorio.** Sin él, el juego no abre (ver el apartado siguiente). Ponerlo en la página, con «Windows 10/11 de 64 bits, tarjeta con Direct3D 12 y shaders 6.0».
- [ ] **Cortafuegos.** El juego tiene red (ENet, cooperativo): al alojar o unirse a una partida Windows puede preguntar por el cortafuegos. Sin probar en limpio: **pendiente de verificar**.
- [ ] **Recursos con licencia limpia**: todo lo que va en `game\assets\` es propio (CC BY-SA 4.0) o CC0 anotado en la tabla de `LICENCIAS.md` (hoy ninguno de terceros). No añadir nada de otras licencias antes de empaquetar.
- [ ] **Redistribución del runtime de Visual C++.** Se reparten `vcruntime140*.dll` y `msvcp140.dll` de la carpeta Redist de Visual Studio 18, algo que las condiciones de Visual Studio permiten para su «código redistribuible» (por la lista `redist.txt`/`REDIST.TXT`). **Pendiente de verificar** con el texto de la licencia de la edición que se usa (Community).
- [ ] **Publicar**: en GitHub Releases, subir el zip y su `.sha256`, con la etiqueta de versión; en itch.io, subir el zip como Windows (por la web o con `butler`) y marcar «en desarrollo».

### Qué pasa en un equipo sin Direct3D 12

El juego **necesita Direct3D 12**: `SdlGpuBackend::Initialize` pide a SDL el dispositivo `"direct3d12"` con shaders DXIL y no tiene otra vía (ni Vulkan, ni Direct3D 11). Si no se puede abrir (Windows 7 u 8, tarjeta de antes de 2015, controlador roto, solo el adaptador por software WARP), `main.cpp` (`ReportGpuFailure`) hace tres cosas: imprime el informe por consola; si se abrió con doble clic, muestra una **ventana de error «Epsilon Infinite: no se puede iniciar»** con las tarjetas encontradas, el veredicto («Este Windows no tiene Direct3D 12», «Windows no encuentra ninguna tarjeta gráfica», «Solo hay un adaptador por software (WARP)…» o «Ninguna tarjeta gráfica admite Direct3D 12 con shaders de modelo 6.0»), el error de SDL y qué probar (actualizar el controlador); y guarda el mismo texto en `%APPDATA%\Epsilon\Nebulosa\diagnostico.txt` «para enviarlo a quien le dio el juego». Después **se cierra con código de salida 1**. No hay modo de compatibilidad. En un Windows sin las DLL de Visual C++ (por ejemplo, una instalación nueva), las cuatro DLL del paquete lo evitan.

Esto sale de leer el código y de ejecutar `--diagnostico` en esta máquina (RX 6600, Direct3D 12_2, shaders 6.7): **no se ha probado en un equipo sin Direct3D 12**; falta comprobar que la ventana sale de verdad.

## 3. Steam

Estado: solo preparado el paquete; no hay integración con Steam ni cuenta de Steamworks.

- **Se puede publicar sin el SDK de Steamworks.** Un juego sin logros, nube ni superposición solo necesita subir una carpeta como depósito (con `steamcmd` o la aplicación de Steamworks) y una configuración de lanzamiento que apunte a `epsilon_game.exe`. El paquete actual sirve como esa carpeta. Sin el SDK no hay nube de partidas, logros ni superposición, y se puede iniciar el `.exe` fuera de Steam: no hay DRM. **Pendiente de verificar** los detalles actuales del proceso de subida de Steam.
- **Integrar el SDK de Steamworks con código AGPL necesita una decisión de licencia.** El SDK es propietario, y la AGPL no permite enlazar código AGPL con una biblioteca propietaria cuyo código no se puede ofrecer, salvo que el titular dé un permiso adicional. Como Chircoric es el titular del copyright, puede: (a) añadir una **excepción propia** (un permiso adicional del apartado 7 de la AGPL para enlazar con Steamworks), o (b) mantener el código AGPL aparte y meter Steam en un **proceso aparte** que se comunique por algo sencillo (tubería, red local), sin enlazar. Si hay contribuciones de terceros hay que contar con sus autores. **Antes de elegir, consejo legal**; esto no es un dictamen.
- **Steam Direct: 100 USD por juego** (cuota por aplicación; Valve la devuelve al llegar a cierta recaudación). Tras pagarla y rellenar los datos de la empresa o persona, hay una **espera de 21 días** antes de poder publicar. La página de la tienda tiene que estar como **«Próximamente» al menos dos semanas** antes del lanzamiento. Las tres cifras vienen del encargo: **pendiente de verificar** (la espera, según mi recuerdo, puede ser de 30 días) y también los datos fiscales y bancarios que pide Valve.
- **Contenido generado por IA.** Steam pide declarar el contenido generado por IA que **llega al jugador** (imágenes, sonidos, textos, modelos del juego o de la página de la tienda), no las herramientas con las que se desarrolla (asistentes de código, autocompletado…). Según el repositorio, los modelos, texturas, sonidos y fuentes son propios y sintetizados con código y Blender; hay que repasar **si algún texto, modelo o sonido publicado salió de una herramienta generativa** (por ejemplo, un modelo de `generate_3d` o diálogos escritos con IA) y declararlo. Las reglas exactas del formulario: **pendiente de verificar**.
- **Marca y página de la tienda**: el nombre «Epsilon» (ver arriba), las capturas (deben ser del juego real), la clasificación por edades y la política de privacidad. **Pendiente de verificar** los requisitos actuales.
- **Para Steam falta, además**: firmar el `.exe`, probar en un Windows limpio, y decidir si hace falta mando y un segundo idioma antes de una página pública.
