# Pacotes de efeitos do Photeko

Um pacote de efeitos acrescenta uma família de transições ao Photeko sem
recompilar o programa. Para instalar: menu ☰ → *Apresentação de slides* → **Pacotes de efeitos…**
→ **Instalar pacote…**, ou pelo terminal:

    photeko --install-pack cinematic-extras-1.0.zip

Nesta pasta:

| Arquivo | O que é |
|---|---|
| `cinematic-extras/` | Pacote de demonstração com 4 transições (Whip Pan, Spin Zoom, Luma Fade, Shake Impact) |
| `cinematic-extras-1.0.zip` | O mesmo, só com o código-fonte: o Photeko compila na instalação |
| `cinematic-extras-1.0-linux-x86_64.zip` | O mesmo, já compilado para Linux 64 bits (Intel/AMD), com o código-fonte junto |
| `template/` | Modelo para criar o seu pacote, com um efeito comentado |
| `make-pack.sh` | Gera o `.zip` de um pacote |

## Como criar um pacote

1. Copie a pasta `template` com outro nome, por exemplo `meus-efeitos`.
2. Edite `pack.ini`: nome, `id` (só letras, números, `-` e `_`), autor,
   descrição e a faixa de números (`ids`).
3. Escreva as transições em `src/*.c`. Cada transição é uma função que
   desenha um quadro:

   ```c
   PHOTEKO_EFFECT( meu_efeito )
   {
       /* from: a foto que sai; to: a foto que entra;
          p: o andamento, de 0.0 a 1.0 */
   }
   ```

   e entra na lista com `PHOTEKO_PACK_EFFECT( "Nome", meu_efeito, 1900 )`.
   O arquivo `include/photeko-pack.h` explica tudo e traz funções de apoio
   (`pk_ease`, `pk_window`, `pk_paint`).
4. Dentro da pasta do pacote, rode `../make-pack.sh`. Para gerar também a
   versão compilada, use `../make-pack.sh --compiled`.

## Regras

- **Números:** cada transição tem um número, gravado nos projetos. Os números
  abaixo de 1000 são do próprio Photeko. Use uma faixa só sua (por exemplo
  1900–1909) e nunca mude os números depois de publicar. O Photeko recusa
  instalar dois pacotes com números em comum.
- **Nome da família:** não pode repetir o de outra família ("Modern",
  "Cinematic"…).
- **No fim (`p = 1.0`)** o quadro deve ser exatamente a foto que entra.
- **Miniaturas:** se o pacote não trouxer `pixmaps/photeko-<número>.png` e
  `.gif` (27 × 18 pixels), o Photeko gera as duas na instalação.
- **Compilar no computador do usuário** exige `gcc`, `pkg-config` e os
  arquivos de desenvolvimento do cairo e da GLib. No Debian/Ubuntu:
  `sudo apt install build-essential pkg-config libcairo2-dev libglib2.0-dev`.
- **Pacote compilado:** é um programa e roda com as permissões do usuário.
  O Photeko avisa antes de instalar. Distribua sempre o código-fonte junto.

## Formato do `pack.ini`

```ini
[pack]
name=Meus efeitos          ; pode ter traduções: name[pt_BR]=...
id=meus-efeitos
version=1.0
author=Seu nome
description=...
api=1                      ; versão da interface de plugins
ids=1900-1909

[build]
sources=src/meus_efeitos.c ; opcional: sem isso, compila todos os src/*.c
plugin=lib/meus-efeitos.so ; opcional: o plugin já compilado
```

Os pacotes instalados ficam em `~/.photeko`: `plugins/<id>.so`,
`pixmaps/photeko-<número>.*` e `packs/<id>/` (o `pack.ini` com a lista do que
foi instalado e uma cópia do código-fonte).
