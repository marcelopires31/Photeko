# Photeko

*In English:* [README.md](README.md)

**Manual do usuário (português):** [`MANUAL.pt_BR.md`](MANUAL.pt_BR.md). A interface está traduzida para o português do Brasil e segue o idioma do sistema
(`LANGUAGE=pt_BR photeko` ou `LANGUAGE=en photeko` para escolher na hora). Nesta lista os nomes dos botões aparecem em inglês, como no código.

Photeko é um **editor de vídeo e criador de slideshows** leve, em **GTK 4** (corta e organiza clipes numa timeline no estilo do Kdenlive e junta fotos, música, títulos, logos e transições), para o Ubuntu 26.04
e distribuições atuais. É desenvolvido por **Marcelo Pires** ([@marcelopires31](https://github.com/marcelopires31)) e baseado no **Imagination 3.6**, de Giuseppe Torelli e colaboradores,
distribuído sob a GNU GPL (veja `COPYING`). Os avisos de direitos autorais originais foram mantidos.

## Interface
- Barra de título com **Novo/Abrir/Salvar**, **Add pictures**, **Add music**, **Preview**, **Export** e um menu
  único (☰) que reúne os antigos menus Slideshow, Slide, View e Help (os atalhos de teclado continuam).
- **Seletor de transições em grade**: miniaturas agrupadas por família, com animação ao passar o mouse
  e o nome da transição na dica. A combo antiga continua por baixo, escondida.
- Painel lateral com seções que abrem e fecham; janela maior por padrão (1280×780).

## Novidades: redes sociais, trabalhos acadêmicos e uso pessoal

- **Tela de Propriedades mais simples**: você escolhe primeiro *onde vai publicar* e o Photeko ajusta formato, tamanho, fps e qualidade; os detalhes técnicos ficam em "Avançado" (fechado por padrão).
- **Presets de exportação prontos** (Slideshow > Propriedades): YouTube Full HD e 4K, Reels / TikTok / Shorts (vertical 9:16), Stories e status do WhatsApp, feed do Instagram (4:5), quadrado (1:1), HD 720p para aulas e e-mail, e SD 480p para arquivos pequenos.
- **Formatos modernos**: MP4 H.264 + AAC (padrão, toca em qualquer lugar), WebM VP9 + Opus e MP4 H.265/HEVC. Os formatos antigos (VOB, OGV, FLV, 3GP) continuam disponíveis.
- **Qualidade**: três níveis (alta, equilibrada, arquivo pequeno) e 24, 25, 30 ou 60 quadros por segundo.
- **Áudio**: AAC 192 kb/s ou Opus 160 kb/s a 48 kHz estéreo e **normalização de volume** (cerca de -16 LUFS, padrão das plataformas), para o vídeo não ficar mais baixo ou mais alto que os outros.
- **Fundo desfocado**: fotos que não preenchem o quadro (por exemplo, foto horizontal em vídeo vertical) ganham um fundo desfocado da própria foto, no lugar das barras pretas.
- **Preencher o quadro**: em *Slide Motion* há o botão "Fill the frame (no bars)". Ele dá zoom na foto até cobrir o vídeo inteiro (sem barras) e você **arrasta a imagem na prévia** para escolher a parte que aparece. A escolha vale também no vídeo exportado.
- **Transições modernas** (família "Modern", a primeira da lista): Smooth Fade, Dip to Black/White, Zoom In/Out, Cross Zoom, Glide (esquerda, direita, cima, baixo), Whip Pan, Spin Zoom e Soft Iris. Todas com aceleração suave. As transições clássicas continuam disponíveis.
- **Estilo dos modelos**: no painel *Template* há *Text color*, *Font* (qualquer fonte instalada; *Default* volta às fontes do modelo), *Size (%)*, *Effect* (padrão, nenhum, sombra, contorno, brilho) e a opção *Move the text by dragging in the preview*: com ela marcada, arrastar a prévia move o texto do modelo em vez da foto (*Reset text position* desfaz). Tudo é salvo no projeto e sai igual no vídeo exportado.
- **Duração do slide**: o campo *Slide Duration* agora pode ser editado também em slides com movimento (Ken Burns / *Fill the frame*); os tempos dos pontos de parada são redistribuídos para somar a nova duração (em segundos inteiros).
- **Barra flutuante**: a barra de título e a barra de ferramentas ficam sobre a prévia como ícones soltos sobre a prévia, com um degradê suave por trás e sem bordas, como no reprodutor de vídeo do Ubuntu. Quando o mouse fica parado sobre a prévia por 3 segundos, a barra some e a prévia ocupa o topo da janela; qualquer movimento do mouse a traz de volta.
- **Tela inicial**: ao abrir o Photeko sem um projeto, aparece "Que tipo de vídeo você quer criar?" com os formatos agrupados por categoria (Redes sociais, Escola/acadêmico, Pessoal). Ao escolher, o editor abre já com a categoria, o formato, o tamanho e a qualidade certos, e os modelos e transições filtrados. Dá para mudar tudo depois em *Video properties*. A tela também oferece *Abrir projeto* e *Mostrar todas as opções*, e pode ser desligada marcando/desmarcando "Show this screen when Photeko starts" (guardado em ~/.config/photeko/welcome.ini).
- **Propriedades de vídeo / categorias** (botão *Video properties* à esquerda da barra de título): escolha o tipo de vídeo — *Redes sociais e notícias*, *Escola e trabalhos acadêmicos*, *Pessoal, família e viagens* ou *Tudo*. A escolha filtra os destinos de publicação, os modelos de slide (incluindo os novos *Data e local* e *Referências e notas*) e as famílias de transição oferecidas (o botão *Random* também respeita o filtro). Slides já existentes nunca perdem o modelo ou a transição; a categoria é salva no projeto e projetos antigos abrem em *Tudo*.
- **Modelos de slide** (painel *Template*, logo abaixo de *Slide Settings*): escolha um modelo e preencha manchete, legenda, marca e crédito. Cada texto tem fonte, tamanho e cor próprios, com degradê escuro sobre a foto. Há sete modelos (os dois últimos, Data e local e Referências e notas, aparecem conforme a categoria). Os cinco principais: Notícia (manchete + legenda, como os posts de portais e redes), Frase centralizada, Citação, Faixa de título (aulas, vídeos) e Capa de trabalho (aulas, relatórios, TCC). A cor de destaque é ajustável. Funciona na prévia, no vídeo exportado e no projeto salvo; nas transições o modelo antigo some e o novo aparece suavemente.
  - As fontes ideais são *Anton* e *Archivo Black* (gratuitas, Google Fonts). Sem elas, o Photeko usa fontes parecidas do sistema.
- **Legendas .srt** (Slideshow > Export subtitles): o texto de cada slide vira uma legenda com o tempo certo, para acessibilidade, YouTube, Moodle e trabalhos acadêmicos.

Projetos antigos continuam abrindo; eles mantêm as barras e o áudio como estavam (as duas opções novas começam desligadas) e podem ser ligadas em Propriedades.

- **Prévia leve em 4K:** ao pré-visualizar, o Photeko renderiza em no máximo 1280 px por lado; a exportação continua na resolução total.
- **Janelas de exportação renovadas:** resumo do vídeo, nome de arquivo sugerido, barra de progresso grande com porcentagem e botão "Show in folder" ao terminar.

- **Vídeo no meio das fotos:** botão **Add video** (ou Arquivo > Import video clips). O clipe vira um slide, então dá para
  misturar fotos e vídeos, usar transições e templates (por exemplo, uma foto de chamada no começo). Em *Video clip* (painel
  da direita) escolha o modelo: tela cheia, entrevista (cartão com cantos arredondados em fundo escuro), cinema ou
  social (fundo desfocado). Dá para colocar nome e legenda (terço inferior animado) e uma marca no canto, e usar o som
  original do clipe (a música abaixa enquanto ele toca). Template novo **Rolling credits**: créditos que sobem pela tela
  (escreva `Função - Nome; Função - Nome` no campo Caption).
  Limites: o som do clipe só aparece no vídeo exportado (a prévia não toca áudio); use *Start (s)* e *End (s)* para cortar o clipe e
  *Split at (s)* + *Split* para dividi-lo em dois slides (dá para colocar fotos ou outro modelo no meio); precisa do ffmpeg/ffprobe (o instalador já cuida disso).

- **Imagens para redes sociais:** botão **Save image**. Salva os slides selecionados (ou todos) como PNG sem perda ou JPEG
  qualidade 95, no tamanho do projeto ou em dobro (2x, mais nítido), já com template e textos. Em *Video properties* escolha
  *Instagram feed 4:5* ou *Quadrado 1:1* para posts e carrosséis.

- **Desfoque automático de fundo (modo retrato):** no painel *Background blur*, marque a caixa e as pessoas da foto ficam
  nítidas enquanto o resto é desfocado; o controle *Strength* ajusta a força. É por slide e fica salvo no projeto. Usa um
  modelo de IA que o `instalar-photeko.sh` configura uma vez (internet, cerca de 200 MB); se precisar refazer, rode
  `photeko-setup-blur` no terminal. Vale também para o vídeo exportado e para o *Save image*.

- **Painel de edição em abas:** o painel lateral agora tem quatro abas: *Transition* (escolha, velocidade em três botões
  Fast/Normal/Slow, duração e *Apply transition and speed to all slides*), *Motion* (movimentos prontos com um clique: Zoom in,
  Zoom out, Pan left/right/up/down, Fill e No motion, com controle de força e *Apply to all slides...*; os pontos de parada
  antigos ficam em *Advanced*), *Text* (template, clipe, texto do slide) e *Effects* (desfoque de fundo e logo).

- **Timeline (versão de teste):** embaixo, ao lado de *Thumbnails*, o botão **Timeline** mostra o vídeo no tempo: régua, faixa dos slides
  - **Música na timeline (fase 2):** a faixa rosa mostra a forma de onda real. Arraste uma música para mudar onde ela começa (fica com contorno branco; espaços viram silêncio), arraste as bolinhas brancas dos cantos para criar *fade in* / *fade out* de cada faixa e dê duplo clique para voltar ao automático. Vale para a prévia, a exportação e fica salvo no projeto. Sem alterações, tudo funciona como antes (faixas em sequência).
  - **Cortar e posicionar na timeline (fase 4):** clique (ou arraste) na régua para marcar um instante; a reprodução começa dali. O botão **Dividir** (tecla S) corta o clipe de vídeo em dois slides ou a música em duas partes; cada parte pode ser arrastada, aparada pelas bordas (música) ou apagada com **Apagar** (tecla Delete). As partes restantes ficam onde estavam. Arrastando sobre a régua você seleciona um trecho (Dividir corta nas duas pontas; Apagar remove o trecho da música selecionada ou do clipe). Há botões **Reproduzir/Parar** e **|<** (voltar ao início) com o relógio na própria timeline. Clique com o botão direito em uma música para fade in/out, volume, normalizar e efeitos (graves, agudos, limpar voz, compressor, eco, silenciar). Nova família de transições **Cinematic** (Blur Dissolve, Light Leak, Zoom Through, Glitch, Parallax Slide, Page Curl, Slice Reveal); as transições clássicas ganharam início e fim suaves. Tela cheia (F11) agora mostra só a prévia, ajustada à tela.
  - **Tempo do título (fase 3):** logo abaixo dos slides há a faixa laranja **Title**. Arraste a barra para escolher quando o título entra, arraste as bordas para mudar quando entra e quando sai, e dê duplo clique para voltar ao padrão (entra no início do slide e fica até o fim). Também dá para digitar os valores na aba **Text** (*Appears after* / *Stays for*). Vale na prévia e na exportação e fica salvo no projeto.
  (largura = duração; as transições aparecem hachuradas antes de cada slide; etiquetas *Title*, *Motion*, *Clip*, *Blur*),
  faixa do *som dos clipes* e faixa de *música* (com o fade final e a parte que passa do fim do vídeo escurecida).
  Durante a prévia um marcador amarelo acompanha a reprodução. Arraste a **borda direita de um slide** para mudar a duração,
  a **borda direita de uma transição** para mudar a velocidade (encaixa em Fast/Normal/Slow) e o **corpo do slide** para mudar
  a ordem. Clicar seleciona o slide e o painel lateral acompanha. Ctrl + roda do mouse (ou o controle) dá zoom; *Fit* ajusta tudo na tela.

- **Identidade visual (marca):** menu ☰ → *Brand kit (logo, colour, font)...*. Escolha o logo (PNG com fundo transparente fica melhor),
  o canto, o tamanho, a opacidade, a cor de destaque e a fonte da sua marca. O logo aparece em todos os quadros do vídeo e no
  *Save image* quando a caixa *Show the logo in this video* está marcada (é por projeto). A cor e a fonte valem para os
  templates novos. O kit fica salvo em `~/.config/photeko/brand.ini`.

- **Títulos animados:** no painel *Template*, campo *Animation* (Smooth, Fade, Slide up, Zoom in, None): o texto entra no começo do slide e
  sai no fim. Aparece na prévia e no vídeo exportado (no editor o texto fica parado).

- **Mais templates de título:** *Elegant title* (serifa com moldura fina), *Colour block* (painel colorido), *Minimal title*
  (canto superior), *Cinema title* (barras pretas), *Chapter number* (número grande), *Sticker* (etiqueta inclinada),
  *Polaroid frame* e *Call to action* (botão "SIGA"). Todos aceitam fonte, cor, efeito e arrastar o texto.

## Instalar
    sudo apt install build-essential libgtk-4-dev libsox-dev intltool pkg-config \
         xsltproc ffmpeg libtool adwaita-icon-theme

    ./configure --prefix=/usr/local
    make -j$(nproc)
    sudo make install        # obrigatório: instala as transições e os ícones

Executar: `photeko`

## Compatibilidade
- Os projetos novos são salvos com a extensão `.photeko` (`.img` é extensão de imagem de disco). Projetos `.img` antigos, inclusive os do Imagination, continuam abrindo; o formato interno não mudou, então basta renomear um `.photeko` para `.img` para abri-lo no Imagination.
- As configurações de janela do Imagination (`~/.config/imagination/imaginationrc`) são lidas na
  primeira execução; depois o Photeko usa `~/.config/photeko/photekorc`.

## Onde cada coisa é instalada
`bin/photeko`, `lib/photeko/*.so` (transições), `share/photeko/pixmaps`, `share/applications/photeko.desktop`,
`share/icons/hicolor/*/apps/photeko.*`, `share/doc/photeko`, `share/locale/*/LC_MESSAGES/photeko.mo`.

## Se as transições não aparecerem
Abra a aba **Messages**: ela lista as pastas pesquisadas, o erro de cada plugin e problemas ao
carregar as miniaturas. A causa mais comum é não ter rodado `sudo make install`.

## Limitações conhecidas
- O seletor de arquivos do GTK 4 não tem pré-visualização de imagem.
- Testado com GTK 4.14 (Ubuntu 24.04). Não testados: arrastar e soltar, tela cheia, reprodução do preview,
  colar slides, o diálogo de slide vazio (gradiente) e áudio com o sox-ng 14.7 do Ubuntu 26.04.
- O ícone atual é provisório (um tupi com o botão de play pairando sobre as mãos); a versão de 16 e 24 px é simplificada.

- **Festive effects and templates:** falling snow, Christmas lights, confetti, fireworks, golden sparkles and balloons (Effects tab, with an Amount slider), plus Christmas, New Year and Birthday templates.

- **Clip sound in the preview**, with fades, volume, normalize and effects (right-click the Clip sound bar). **Language** menu (system, English, Portuguese).

- **Undo/redo** (Ctrl+Z / Ctrl+Y), **three music rows** and a **Select tool** on the timeline.

- **Ferramentas de edição do Kdenlive na timeline (GTK 4, a interface continua a mesma):** menu de ferramentas com
  *Seleção*, *Intervalo*, *Navalha* (X; Shift+clique corta todas as trilhas), *Espaçador* (M), *Ondulação* (ripple),
  *Rolagem* (roll) e *Deslizar* (slip); **ímã** (snapping) nas bordas, músicas, marcadores e no instante marcado;
  **marcadores** (G, com nome, Ctrl+←/→ para pular); **zona** I/O com *retirar* (Z) e *extrair* (Shift+X);
  **cabeçalhos de trilha** com som (mudo) e cadeado (trava) para V1, Título, A1 e A2–A4; músicas presas à sua trilha e
  arrastáveis entre A2–A4; Shift+Delete apaga e fecha o espaço; navegação por quadro, segundo, ponto de edição, Home/End.
  Marcadores, trilhas mudas/travadas e a trilha de cada música ficam salvos no projeto. Detalhes no manual, seção 10.

- **Títulos em camadas (trilhas T1 e T2):** os templates não ficam mais presos ao início de um slide. Cada título é uma camada
  com início e duração próprios, que pode atravessar transições e vários slides; a legenda (terço inferior + marca do canto) dos
  clipes também é uma camada, então sobreposições ficam visíveis e controláveis. Botão direito em T1/T2 para adicionar,
  arrastar para mover/aparar/trocar de trilha, Delete para apagar, Navalha para cortar. Projetos antigos são convertidos ao abrir.
- **Prévia sem travar:** som da prévia preparado em segundo plano (e reaproveitado se nada mudou), próxima foto carregada
  antecipadamente, clipes decodificados em uma thread e o editor não é mais redesenhado a cada slide durante a reprodução.

## Créditos

- **Photeko** — © 2026 Marcelo Pires ([@marcelopires31](https://github.com/marcelopires31)): versão em GTK 4 e todas as
  novidades (edição na linha do tempo, clipes de vídeo, títulos em camadas e templates, logos e edição direta na prévia,
  transições cinematográficas, pacotes de efeitos, predefinições de exportação, painel de mídia e o pacote para Ubuntu).
- **Imagination** — © 2009–2019 Giuseppe Torelli e colaboradores ([imagination.sf.net](http://imagination.sf.net)),
  o criador de slideshows em que o Photeko se baseia.

Software livre sob a **GNU GPL** (versão 2 ou posterior). Veja `AUTHORS`, `COPYING` e `ChangeLog`.
