# Bibliotecas single-header stb (M2+)

Coloque aqui os arquivos oficiais da biblioteca [nothings/stb](https://github.com/nothings/stb) quando habilitar texturas PNG/JPG e exportação PNG:

- `stb_image.h` — leitura de texturas (`.png`, `.jpg`) no Marco M2.
- `stb_image_write.h` — escrita de imagens `.png` em `ImageWriter::savePNG`.

Enquanto `stb_image_write.h` não estiver presente, `ImageWriter::savePPM` funciona nativamente sem dependências externas.
