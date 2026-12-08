# FNS Album

**Servidor Web Local e Galeria Instantânea para todo o Álbum do Nintendo Switch.**

Desenvolvido por **feliphexp (FNS)**.

![FNS Album Icon](icon.jpg)

## Recursos

- **Conexão direta pelo Wi-Fi atual:** basta escanear **1 único QR Code** na tela do Switch (sem desconectar da sua rede).
- **Todo o Álbum unificado:** lê automaticamente `emummc.ini`, `sdmc:/emuMMC/*/Nintendo/Album` e `sdmc:/Nintendo/Album`, ordenando do mais recente para o mais antigo.
- **Galeria Web Mobile-First (Dark Mode):** grid responsivo de 3 colunas, filtros (**Todos**, **Fotos**, **Vídeos**), *Infinite Scroll* paginado (`/api/media`) e **Lightbox em tela cheia** com player de vídeo HTML5 (`HTTP 206 Partial Content` para seek suave) e **Web Share API**.
- **Seleção Múltipla e Download em Lote:** baixe várias fotos e vídeos de uma vez em um único arquivo `.zip` gerado no navegador ou em downloads sequenciais.
- **Atualização Automática via GitHub Releases:** verifica novas versões automaticamente ao abrir e atualiza o `.nro` direto pelo console apertando `[Y]`.

## Instalação

1. Baixe `FNSAlbum.nro` na página de [Releases](https://github.com/feliphexp/FNS-Album/releases/latest).
2. Copie para o cartão SD do Nintendo Switch em:
   ```text
   sdmc:/switch/FNSAlbum/FNSAlbum.nro
   ```
3. Abra pelo **Homebrew Menu**.

## Controles no Nintendo Switch

- **`X`** — Reindexar o álbum
- **`Y`** — Verificar / Instalar atualização pelo GitHub Releases
- **`+`** — Encerrar servidor e sair

## Compilação (devkitPro / devkitA64)

```bash
dkp-pacman -S switch-dev switch-sdl2 switch-sdl2_ttf switch-curl switch-mbedtls
make
```
