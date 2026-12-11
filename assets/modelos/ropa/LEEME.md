# Ropa en Blender (sin gastar créditos de Tripo)

Prendas sacadas de la **superficie del cuerpo** del avatar (`../avatar/avatar.blend`), con las mismas
formas (shape keys) que el cuerpo, así que se mezclan igual que la ropa interior. Hechas con
`construir_ropa.py`; son propias (CC BY-SA 4.0, ver `../LICENCIA.txt`).

```
"C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" --background --factory-startup ..\avatar\avatar.blend --python construir_ropa.py -- ropa.blend hoja
```

- **No guarda `avatar.blend`**: solo lo lee. Escribe `ropa.blend` (solo las prendas) y, con `hoja`,
  tres hojas de capturas: `hoja_frente.png`, `hoja_atras.png` y `hoja_complexion.png` (mujer, pecho y
  cadera grandes, robusta) para ver que siguen al cuerpo.
- Si otra sesión está guardando `avatar.blend` en ese momento, copia el archivo y lánzalo sobre la copia.
- Trampa: `avatar.blend` guarda **todas las formas con valor 1**. Para ver el cuerpo neutro hay que
  ponerlas a 0 (lo hace el guion en las hojas y en las prendas que guarda).

## Lote 1 (9 prendas)

`camiseta`, `camisa`, `sudadera` (capucha en la nuca, canguro, elásticos), `vaqueros`, `cargo` (con
bolsillos), `shorts`, `falda` (A, anillos), `vestido` (corpiño + falda) y `mono` (manga larga, cinturón).

## Cómo se define una prenda

Una lista de **campos escalares** sobre la posición neutra (>= 0 se queda): alturas, escote, `manga(u)`
(distancia recorrida a lo largo del brazo, hombro → codo → muñeca → mano) y `sisa`. Los triángulos del
cuerpo se recortan con ellos y se separan de la piel a lo largo de la normal una cantidad que depende
de la posición (`rel_*`): holgura general, cuello levantado, puños, bolsillos, elásticos. La falda no
cabe en ese método (se abre alrededor de las piernas): son anillos cuya envolvente sigue las caderas y
muslos de **cada** forma del cuerpo y se abre hacia abajo (`vuelo`).

Añadir una prenda: una entrada en `PRENDAS` (campos + función de relieve + color) y volver a lanzar.

## Prendas modeladas (estilo MPFB): `modelar_prendas.py`

```
"C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" --background --factory-startup ..\avatar\avatar.blend --python modelar_prendas.py -- camiseta vaqueros
```

Toma el patrón de `ropa.blend` (hay que lanzar antes `construir_ropa.py`) y por prenda: quads limpios
(QuadriFlow, con los bordes alisados), simulación de tela (gravedad, choque con el cuerpo, sujeta por el
canesú o la cintura), grosor con borde, UV y **atado al cuerpo como un `.mhclo`**: triángulo del cuerpo,
baricéntricas y desplazamiento en el marco local, con lo que se rehace para cada forma del cuerpo.
Escribe `prendas.blend` y las hojas `modelo_frente/lado/atras/complexion.png`. Los ajustes de tela
(masa, tensión, flexión, sujeción, grosor) están en `PRENDAS` al principio del guion. Unos 25 s por prenda.

Referencia de nivel: las prendas CC0 de MPFB (en la extensión de Blender, `mpfb/data/clothes/`), de
2 000 a 8 000 vértices. Las nuestras son propias; si alguna vez se usa una de MPFB, anotarla en `LICENCIAS.md`.

Formas del cuerpo en la prenda (el juego las **suma**, así que cada una debe valer sola y sumada):
- El cambio de cada forma se **alisa sobre la prenda** (`alisado_formas`): la tela sigue la forma grande
  del cuerpo, no pezones, abdominales ni surcos.
- En las prendas con `caida` (camiseta), cada forma **añade** la caída de lo que ella abulta: bajo un pecho
  o una barriga que crece, la tela baja recta en vez de volver a la piel. Nunca resta la caída neutra
  (si restara, al sumar varias formas la tela volvería a pegarse).
- Por último, la tela no entra en la piel de esa forma; el empuje se reparte en tienda alrededor del punto.
  La forma neutra pasa por lo mismo, para que las formas que no tocan la prenda no se guarden.

Hojas de control: `modelo_complexion.png` y `modelo_complexion_lado.png` (mujer, pecho y cadera grandes, robusta).

## Pendiente

- Integrarlas en el juego: `exportar_avatar.py` (otra sesión trabaja en `avatar/`), ranura en `AvatarOutfit`
  y textura/tinte. Ahora solo existen en `ropa.blend`.
- Pesos de hueso: las prendas del cuerpo pueden copiarlos de `cuerpo` (mismo orden de vértices por
  mezcla de vértices del cuerpo, ver `Superficie.idx/w`); la falda y el vestido necesitan pesos propios.
- Razas (`cuerpo_<raza>`): el método vale con cualquier malla de cuerpo; falta lanzarlo por raza.
- Prendas clásicas (gabardina, levita, jubón, capa), calzado y guantes.
