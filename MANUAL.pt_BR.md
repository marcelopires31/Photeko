# Manual do Photeko

O Photeko transforma fotos e clipes de vídeo em vídeos com música, movimento e títulos, para redes sociais,
trabalhos escolares e lembranças pessoais. Este manual usa os nomes que aparecem na interface em português.
Se o seu sistema estiver em outro idioma, o Photeko abre nele; para forçar o português, execute
`LANGUAGE=pt_BR photeko`, e para o inglês, `LANGUAGE=en photeko`.

## Como o Photeko funciona

Um vídeo no Photeko é uma sequência de **slides** (fotos ou clipes de vídeo) com **transições** entre eles, **títulos** e
**logos** por cima e **música** por baixo. O caminho de sempre é este:

1. **Traga a mídia:** fotos, clipes e músicas entram pela aba *Mídia* ou pelos botões *Fotos*, *Vídeo* e *Música*.
2. **Organize:** cada foto ou clipe vira um slide. Mude a ordem e a duração nas *Miniaturas* ou na *Linha do tempo*.
3. **Dê vida:** escolha transições (aba *Transição*) e movimentos de câmera (aba *Movimento*).
4. **Escreva:** títulos prontos (aba *Texto*) viram camadas nas trilhas T1 e T2; arraste-os e redimensione-os na prévia.
5. **Marque:** coloque logos (aba *Efeitos*) e efeitos festivos.
6. **Ponha som:** músicas nas trilhas A2–A4, com fades e efeitos; clipes podem manter o som deles.
7. **Confira e exporte:** veja na prévia (Espaço) e clique em *Exportar*. O vídeo sai igual ao que você viu.

## 1. Primeiros passos

1. Abra o Photeko. Sem um projeto, aparece a **tela inicial**: *Que tipo de vídeo você quer criar?*
   - **Redes sociais e notícias:** formatos vertical e quadrado, templates de notícia e citação, transições dinâmicas.
   - **Escola e trabalhos acadêmicos:** formatos de aula e relatório, templates de título e referências, transições calmas.
   - **Pessoal, família e viagens:** templates de data e local, todo tipo de transição.
   - *Mais formatos* mostra os formatos extras (4K, Web, e-mail, DVD...).
   - *Mostrar todas as opções* começa em Full HD, sem filtro de formatos, templates ou transições.
   - Para não ver mais a tela, desmarque *Mostrar esta tela ao iniciar o Photeko*.
2. Escolha um formato. O editor abre já configurado; dá para mudar tudo depois em **Propriedades**.
3. Clique em **Fotos** e escolha as imagens (Ctrl ou Shift selecionam várias).
4. Clique em **Música** para adicionar uma ou mais músicas.
5. Clique em **Exportar**, escolha o nome do arquivo e espere a barra chegar a 100%.

Salve o projeto (Ctrl+S) para continuar depois. Os projetos novos têm a extensão `.photeko`. Projetos `.img` antigos (inclusive do Imagination) continuam abrindo.

## 2. A janela

- **Barra de cima:** à esquerda novo, abrir, salvar, **Fotos**, **Vídeo**, **Música** e **Propriedades**; à direita o botão de
  **prévia** (play), **Salvar imagem**, **Exportar** e o menu ☰ (todos os outros comandos e os atalhos de teclado).
- **Prévia** no centro. Embaixo dela fica o **player**: voltar ao início, voltar 5 s, tocar/pausar, avançar 5 s e o
  relógio (*tempo atual / duração*). A **pausa** guarda o ponto: tocar de novo continua dali, inclusive no meio de uma
  transição. Ao chegar ao fim, o próximo play começa do início. Teclas: **Espaço** (tocar/pausar), **K** (pausa),
  **L** (toca) e **J** (volta 5 s), como no Kdenlive. O Espaço funciona em qualquer parte da janela, mesmo com um
  botão selecionado; só não funciona enquanto você digita num campo de texto (aí ele digita um espaço).
- **Painel da direita** com as abas *Mídia*, *Vídeo*, *Áudio* e *Mensagens*. Em *Vídeo* há quatro abas: Transição,
  Movimento, Texto e Efeitos.
- **Embaixo:** *Miniaturas* (lista dos slides) ou *Linha do tempo*. Alterne pelos dois botões.
- A aba *Mensagens* mostra avisos e erros (por exemplo, transições que não carregaram).

## 3. Slides, fotos e clipes

### Mídia do projeto

A aba **Mídia** guarda todas as fotos, vídeos e músicas do projeto, fora da timeline (como a "lixeira de projeto"
do Kdenlive). Cada item tem uma miniatura (ou um ícone, para vídeos e músicas) e, nas músicas, a duração.

- **Importar…** só adiciona os arquivos à lista, sem mexer na timeline. Também dá para arrastar arquivos do
  gerenciador de arquivos para a lista.
- Os botões *Fotos*, *Vídeo* e *Música* do topo continuam colocando direto na timeline, e o arquivo também
  aparece na lista.
- **Arraste da lista para a timeline:** fotos e vídeos na trilha **V1** entram entre os slides, no ponto onde você
  soltar (uma linha azul mostra onde). Músicas em **A2, A3 ou A4** começam no tempo em que você soltar, nessa trilha.
  Dá para selecionar vários itens (Ctrl ou Shift) e arrastar todos juntos.
- **Duplo clique** ou **Colocar na timeline** põe os itens selecionados no fim.
- **Tirar da lista** só tira da lista: o que já está na timeline continua lá.
- O filtro à direita mostra só fotos, só vídeos ou só músicas.
- A lista é salva no projeto.

Cada foto ou clipe é um **slide**. Na lista de miniaturas, arraste para mudar a ordem; use o menu ☰ para
copiar, colar, girar, espelhar e excluir. Também existe o **slide vazio** (cor sólida ou gradiente), útil para fundos.

- **Fotos de celular** chegam na posição certa: o Photeko lê a orientação gravada pela câmera e gira (ou espelha) a foto ao importar.
- ☰ → *Slide* → **Ordenar pela data das fotos** coloca os slides na ordem em que as fotos foram tiradas (data gravada pela
  câmera; quando não existe, a data do arquivo). Slides vazios e de texto continuam logo depois do slide que estava antes deles.
  Dá para desfazer com Ctrl+Z.
- Fotos que não preenchem o quadro (por exemplo, foto em pé num vídeo deitado) podem ganhar um **fundo desfocado** com a
  própria foto, no lugar das barras pretas: *Propriedades* → *Fundo desfocado para fotos que não preenchem o quadro*.

### Clipes de vídeo
**Vídeo** (ou ☰ → *Importar clipes de vídeo*) coloca um clipe como slide, misturado às fotos, com transições e
templates. Na seção *Clipe de vídeo* (aba Texto):
- **Modelo:** quadro inteiro, entrevista (cartão sobre palco escuro), cinema ou social (fundo desfocado).
- **Nome, Subtítulo e Marca do canto:** terço inferior animado e marca no canto superior direito (use `;` para mudar de linha). Ao escrever o primeiro texto, essa legenda vira uma camada azul na trilha **T1** (cerca de 6 s a partir do início do clipe): dá para arrastá-la, mudar a duração, levá-la para T2 ou apagá-la. Ao dividir um clipe, a legenda fica só na primeira parte.
- **Início / Fim:** cortam o clipe. **Dividir em (s)** + **Dividir** parte o clipe em dois slides, e você pode colocar fotos no meio.
- **Usar o som do próprio clipe**, com **Volume do clipe** e **Música (%)**, que é o volume da música de fundo enquanto o clipe toca
  (0 = música muda, 100 = sem abaixar). O som dos clipes toca na prévia e no vídeo exportado.

### Velocidade e efeitos do clipe

Na mesma seção, **Velocidade e efeitos** muda o ritmo do clipe. O trecho do arquivo (Início e Fim) continua o mesmo: o
clipe fica mais longo ou mais curto na linha do tempo, e o que vem depois se ajusta sozinho.

- **Velocidade (%):** 100 = como foi gravado, 50 = câmera lenta, 200 = duas vezes mais rápido (de 10 a 400). Os botões
  **¼× ½× 1× 2× 4×** escolhem as velocidades mais usadas.
- **Manter o tom das vozes** (ligado): as vozes continuam com o tom normal em qualquer velocidade. Desligado, o som acompanha
  a velocidade, como uma fita: mais lento fica mais grave e mais rápido, mais agudo.
- **Congelar no início (s)** e **Congelar no fim (s):** o primeiro ou o último quadro fica parado por esse tempo, em silêncio.
  Para congelar no meio do clipe, divida-o nesse ponto e congele o fim da primeira parte.
- **Tocar (vezes):** repete o trecho, uma vez seguida da outra (até 20).
- **De trás para frente:** o clipe toca ao contrário, com o som também invertido. O Photeko prepara uma cópia invertida em
  segundo plano (em `~/.cache/photeko/reversed`); até ela ficar pronta, a prévia toca para frente. A exportação espera a
  cópia ficar pronta.
- **Bumerangue (vai e volta):** toca o trecho para frente e depois de trás para frente, como o bumerangue das câmeras de
  celular. Junte com *Tocar (vezes)* para repetir o vai e volta.
- Na linha do tempo, o clipe mostra uma etiqueta com o efeito (por exemplo *50%*, *2×*, *Invertido*, *Bumerangue · 2×*,
  *Congelado*).
- **Dividir** funciona em clipes acelerados, lentos ou invertidos. Clipes que se repetem ou em bumerangue não podem ser
  divididos: ponha *Tocar* em 1 vez e desligue o *Bumerangue* antes.
- Tudo vale para a prévia e para o vídeo exportado, é salvo no projeto e pode ser desfeito com Ctrl+Z.

## 4. Aba Transição

- Escolha a transição na grade (miniaturas por família; **Aleatória** sorteia uma). As famílias *Modern* e *Cinematic* são as mais indicadas.
- **Cinematic:** *Blur Dissolve* (desfoca e dissolve), *Light Leak* (clarão quente de filme), *Zoom Through* (mergulho com rastro), *Glitch* (falha digital com cores separadas), *Parallax Slide* (a nova foto desliza com sombra sobre a antiga), *Page Curl* (virar de página) *Slice Reveal* (tiras que sobem em cascata), *Golden Flare* (clarão dourado que cruza a tela), *Film Burn* (queima de película com bordas quentes), *Camera Flash* (flash branco de câmera), *Bokeh Lights* (luzes desfocadas que crescem e somem), *Light Sweep* (faixa de luz que varre a foto), *Prism Split* (zoom com fantasmas vermelho e azul) e *Dip to Black* (escurece e clareia).
- As transições clássicas (barras, relógio, losango etc.) agora começam e terminam suavemente, em vez de andar em velocidade constante.
- **Velocidade da transição:** Rápida, Normal ou Lenta (1, 4 ou 8 segundos), ou **qualquer duração** de 0,5 a 10 s no campo ao lado
  (passos de 0,1 s). Com um valor livre, nenhum dos três botões fica marcado.
- **Duração do slide em seg.:** quanto tempo a imagem fica parada.
- **Aplicar transição e velocidade a todos os slides** copia as escolhas do slide atual para todos.

### Pacotes de efeitos

Pacotes de efeitos acrescentam famílias de transições sem precisar recompilar o Photeko.

- **Instalar:** menu ☰ → *Apresentação de slides* → **Pacotes de efeitos…** → **Instalar pacote…** e escolha o arquivo
  `.zip` (ou `.tar.gz`). Pelo terminal: `photeko --install-pack arquivo.zip`.
- **Com código-fonte:** o Photeko compila o pacote neste computador. Para isso precisa de `gcc`, `pkg-config` e dos
  arquivos de desenvolvimento do cairo e da GLib. Se faltar algo, ele diz exatamente o quê e o comando para instalar
  (no Debian/Ubuntu: `sudo apt install build-essential pkg-config libcairo2-dev libglib2.0-dev`).
- **Já compilado:** o Photeko confere se o plugin serve para este computador (32/64 bits e processador) e avisa que um
  pacote compilado é um programa: instale só os que vierem de quem você confia.
- As transições novas aparecem **na hora**, numa família própria logo depois de *Cinematic*. Se o pacote não trouxer
  miniaturas, o Photeko gera a imagem e a animação de cada transição.
- Cada pacote usa uma faixa própria de números de transição (de 1000 para cima). O Photeko recusa instalar dois
  pacotes com números em comum, porque os projetos guardam a transição de cada slide pelo número.
- **Remover:** selecione o pacote e clique em **Remover**. Os slides que usam as transições dele continuam funcionando
  até fechar o Photeko; ao abrir o projeto de novo sem o pacote, eles ficam sem transição e a aba Mensagens avisa qual
  pacote falta.
- Os pacotes ficam em `~/.photeko` (plugins, miniaturas e uma cópia do código-fonte).
- **Criar o seu pacote:** a pasta `effect-packs` do código do Photeko tem um modelo comentado, o script `make-pack.sh`
  e o pacote de demonstração *Cinematic Extras* (Whip Pan, Spin Zoom, Luma Fade e Shake Impact). Veja o
  `effect-packs/README.md`.

## 5. Aba Movimento

Um clique aplica um movimento nos slides selecionados: **Aproximar**, **Afastar**, **Deslizar** (esquerda, direita,
cima, baixo), **Preencher** (zoom até cobrir o quadro, sem barras; depois arraste a imagem na prévia para escolher a parte visível)
e **Sem movimento**. **Intensidade (%)** regula a distância do movimento. **Aplicar a todos os slides...** repete o efeito em todos.
Em *Avançado: pontos de parada* ficam os controles manuais do movimento (Ken Burns).

## 6. Aba Texto

- **Template:** os títulos agora são **camadas** nas trilhas **T1** e **T2** da linha do tempo, com início e duração próprios (veja a seção 10). Com um slide selecionado e nenhum título sobre ele, escolher um modelo aqui cria um título sobre esse slide (a partir do instante marcado, se ele estiver no slide). Com um título selecionado (clique nele na linha do tempo), este painel edita esse título; escolher *Nenhum* o remove. Preencha *Manchete*, *Legenda*, *Marca* e *Crédito*. São 16 modelos (notícia, frase de impacto,
  citação, terço inferior, capa de título, data e local, referências, créditos subindo, título elegante, bloco de cor,
  minimalista, cinema, número de capítulo, adesivo, Polaroid e chamada para ação). Os modelos são filtrados pelo tipo de vídeo escolhido.
- **Cor de destaque, Cor do texto, Fonte, Tamanho (%), Efeito** (sombra, contorno, brilho). A posição e o tamanho se ajustam direto na
  prévia (veja *Mover e redimensionar na prévia*, abaixo); **Restaurar posição do texto** devolve o título ao lugar original.
- **Animação:** *Suave* (padrão: entra com fade e leve subida, sai com fade), *Fade*, *Subir*, *Aproximar* ou *Nenhuma*.
- **Começa em (s)** e **Fica por (s):** o momento do vídeo em que o título entra e quanto tempo fica. Um título pode atravessar transições e vários slides.
- Mais abaixo está o texto livre do slide (legenda com negrito, itálico, cor, alinhamento, bordas e posição).

### Mover e redimensionar na prévia

Textos e logos se ajustam direto na prévia, sem precisar ligar nenhuma opção:

- **Clique** num título, no texto do slide, na legenda de um clipe ou numa logo para selecioná-lo: aparece um contorno azul.
- **Arraste** para mover. Ao chegar perto das margens, das bordas ou do centro do quadro, ele **encaixa**, e uma linha rosa
  mostra onde. Segure **Shift** para mover livremente, sem encaixe.
- **Puxe um canto** (os quadradinhos brancos) para mudar o tamanho; o canto oposto fica parado. Isso vale para títulos e logos;
  o tamanho do texto do slide continua sendo a fonte.
- **Setas** do teclado movem 1 pixel; com **Shift**, 10 pixels. **Esc** tira a seleção.
- Na legenda de um clipe, o **nome** (terço inferior) e a **marca do canto** se movem cada um por conta própria.
- Clicar fora de qualquer texto ou logo continua movendo a foto (quando ela está ampliada), como antes.
- Tudo pode ser desfeito com **Ctrl+Z**, é salvo no projeto e sai no vídeo exportado exatamente onde ficou na prévia.

## 7. Aba Efeitos

- **Desfoque do fundo:** deixa as pessoas nítidas e desfoca o resto (modo retrato). Ajuste a *Intensidade*. Na primeira vez é preciso baixar
  um modelo de IA (cerca de 200 MB): o instalador faz isso, ou execute `photeko-setup-blur` no terminal.
- **Logos:** liga ou desliga o logotipo da identidade visual neste vídeo e permite **adicionar outras logos** (patrocinadores,
  parceiros, um selo). Em **Adicionar logo...** escolha uma ou várias imagens (PNG com fundo transparente fica melhor). Cada logo
  tem **opacidade** e, se quiser, um intervalo de tempo (**De** ... **até** ... segundos; *até 0* = até o fim do vídeo). Posicione e
  redimensione arrastando na prévia; **Delete** (com a logo selecionada na prévia) ou o botão **×** a remove.

### Efeito festivo e datas especiais
Na aba **Efeitos**, a seção **Efeito festivo** desenha animações sobre a imagem (sob o texto), com entrada e saída suaves: neve caindo, luzinhas de Natal, confete, fogos de artifício, brilhos dourados e balões subindo. O controle **Quantidade** ajusta a intensidade. O efeito é salvo por slide e aparece na prévia e no vídeo exportado.
Na aba **Texto**, os modelos **Mensagem de Natal**, **Mensagem de Ano Novo** e **Aniversário** trazem moldura, enfeites e textos de exemplo, e já ativam um efeito combinando (neve, fogos ou confete). Você pode trocar ou remover o efeito depois.

### Som do clipe e idioma
O som dos clipes de vídeo agora toca na prévia junto com a música. Na **linha do tempo**, clique com o botão direito na barra **Clip sound** de um clipe para ajustar fade in/out, volume, normalizar e efeitos (graves, agudos, limpar voz, compressor, eco, silenciar), igual às músicas.
Para trocar o idioma do programa, abra o menu (☰) → **Idioma** → *Padrão do sistema*, *English* ou *Português (Brasil)*. A mudança vale na próxima vez que o Photeko abrir.

### Desfazer, trilhas e seleção
**Ctrl+Z** desfaz e **Ctrl+Y** (ou Ctrl+Shift+Z) refaz; também há o menu **Editar**. O histórico guarda até 60 passos e é zerado ao abrir ou criar um projeto.
A linha do tempo tem **três trilhas de música**: faixas que se sobrepõem no tempo vão sozinhas para a trilha de baixo, então basta arrastar uma música sobre outra para ouvir as duas juntas. Depois da primeira edição na linha do tempo, cada música **fica na sua trilha** (A2, A3 ou A4), como no Kdenlive; para trocar de trilha, arraste a música para cima ou para baixo. Com a ferramenta **Intervalo** (menu de ferramentas da timeline), arraste sobre qualquer trilha para marcar um trecho; depois use **Dividir** ou **Apagar**. Clique antes em uma trilha de música para agir só nela.
Cada áudio (música ou som de clipe) entra na timeline com o volume original; a música **não** abaixa sozinha quando um clipe começa. Se o clipe e a música estiverem juntos e você quiser calar uma parte, divida o clipe e use **Silenciar** no menu do botão direito da barra *Clip sound*, ou baixe o volume.
O som é tocado com o ffplay (já vem com o ffmpeg).

## 8. Identidade visual

☰ → *Identidade visual (logotipo, cor, fonte)...*: escolha o logotipo (PNG com fundo transparente fica melhor), o canto, o tamanho, a opacidade,
a cor de destaque e a fonte. O logotipo aparece em todos os quadros e no *Salvar imagem* quando *Mostrar o logotipo neste vídeo* está marcado
(por projeto). A cor e a fonte valem para os templates novos. O kit fica em `~/.config/photeko/brand.ini`.
O logotipo também pode ser **arrastado e redimensionado na prévia**; esse lugar vale só para o projeto. Trocar o canto ou o tamanho
na identidade visual devolve o logotipo ao canto escolhido.

## 9. Música

- Aba *Áudio* do painel: lista as músicas na ordem de reprodução (adicionar, remover, subir e descer), com o tempo total e a duração do *fade final*.
- Músicas com taxas diferentes são avisadas; o Photeko oferece ajustar ao exportar.
- **Linha do tempo:** arraste uma música para escolher onde ela começa (o contorno branco indica início manual; espaços ficam em silêncio),
  arraste as bolinhas brancas dos cantos para fazer *fade in* e *fade out* de cada música, e dê duplo clique para voltar ao automático.
  A forma de onda é a real. Valem na prévia, na exportação e ficam salvos no projeto.
- A música que passa do fim do vídeo é cortada (a parte escurecida na linha do tempo).
- **Ajustar as fotos à música** (botão na aba *Áudio*, ou menu ☰ → *Slide*): dá a mesma duração a todas as fotos para o vídeo
  terminar junto com a última música. Clipes e transições mantêm a duração, e os títulos continuam no mesmo ponto do slide
  em que estavam. Fotos com movimento usam segundos inteiros. Se a música for curta demais, o Photeko avisa. Ctrl+Z desfaz.
- Onde uma música é cortada ou dividida sem fade, o Photeko põe um fade curtinho (12 milésimos de segundo) para o corte não
  dar estalo. O mesmo vale para o som dos clipes cortados.
- Músicas também podem ser arrastadas da aba **Mídia** direto para a trilha e o tempo desejados.

## 10. Linha do tempo

Clique em **Linha do tempo** (embaixo). A **divisória** entre a prévia e a linha do tempo pode ser arrastada para cima ou para baixo; se a linha do tempo ficar menor que as trilhas, role a roda do mouse sobre os nomes das trilhas (ou use a barra à direita) para ver as de baixo. As faixas, de cima para baixo:
1. **Régua** de tempo. Durante a prévia, um marcador amarelo acompanha a reprodução.
2. **Slides:** largura = duração. A parte hachurada antes de cada slide é a transição. Etiquetas mostram Movimento, Clipe e Desfoque.
3. **T1 e T2 – Títulos:** cada título (laranja) ou legenda de clipe (azul) é uma camada com início e duração próprios. T2 fica por cima de T1.
4. **Som do clipe** (verde-água) e **música** (rosa).

O que dá para fazer com o mouse:
- Arrastar a **borda direita de um slide** muda a duração (passos de 0,1 s; clipes não passam do que o vídeo tem).
- Arrastar a **borda da transição** muda a duração dela, de 0,5 a 10 s, em passos de 0,1 s.
- Arrastar o **corpo do slide** muda a ordem (uma linha turquesa mostra onde ele cai).
- **Títulos:** clique em um título para editá-lo no painel lateral (aba Texto). Arraste-o para mudar quando entra (com o ímã, gruda nas bordas dos slides, músicas e marcadores), arraste as **bordas** para mudar o começo e o fim, e para cima/baixo para trocar entre T1 e T2. **Botão direito** em um lugar vazio de T1/T2 → *Novo título aqui* (escolha o modelo); em um título → *Duplicar* ou *Apagar título*. **Duplo clique** em lugar vazio cria um terço inferior ali. **Delete** apaga o título selecionado; a **Navalha** corta um título em dois. Ondulação, Espaçador e Extrair zona levam junto os títulos que vêm depois.
- Arrastar **músicas** e **bolinhas de fade** (seção 9).
- **Player da timeline:** os botões ⏮ (início), ▶ / ⏸ (tocar/pausar) e o relógio ficam na barra da timeline. A reprodução (com música) começa no instante marcado.
- **Clicar na régua** marca um instante: uma linha turquesa aparece e a reprodução começa dali (slide, movimento e música acompanham).
- **Selecionar um trecho:** arraste sobre a régua. A faixa turquesa mostra a duração; **Dividir** corta nas duas pontas e **Apagar** remove o trecho da música selecionada (ou, sem seleção, do clipe que o contém ou da única música naquele ponto). **Esc** limpa a seleção.
- **Cortar (Dividir):** com um instante marcado, o botão **Dividir** (tecla **S**) corta o clipe de vídeo em dois slides ou a música (se uma faixa estiver selecionada, é ela que é cortada). Cada parte pode ser arrastada, aparada pelas bordas ou apagada.
- **Apagar:** selecione um trecho de música (clique nele, contorno turquesa) ou slides e use **Apagar** (tecla **Delete**). Os demais trechos de música ficam onde estavam; arraste-os se quiser fechar o espaço.
- **Efeitos de áudio (botão direito):** clique com o botão direito em uma faixa de música. O menu tem *fade in* e *fade out* (em segundos), **volume** (−30 a +12 dB), **Normalizar volume** (leva a faixa a −16 LUFS) e os efeitos reforçar graves, reforçar agudos, limpar voz (tira zumbido e chiado), equilibrar partes altas e baixas, eco e silenciar. As mudanças valem na hora, na prévia e na exportação, e ficam no projeto. A faixa ganha a marca [FX]. Ao dividir uma faixa, as duas partes mantêm os efeitos.
- **Aparar música:** arraste a borda esquerda ou direita de uma faixa para cortar o começo ou o fim dela.
- **Ctrl + roda do mouse** dá zoom; a roda rola; **Ajustar** encaixa tudo na tela. Clicar em um slide o seleciona.

### Ferramentas de edição do Kdenlive

A barra da linha do tempo tem um **menu de ferramentas** (começa em *Seleção*), o botão **Ímã** e o botão **Marcador**. À esquerda de cada trilha há um **cabeçalho** com o nome (V1 Slides, T1/T2 Títulos, A1 Som do clipe, A2–A4 Música), o **alto-falante** (tira o som da trilha na prévia e na exportação) e o **cadeado** (trava a trilha: nada pode ser movido, aparado ou cortado nela). Tudo isso fica salvo no projeto.

| Ferramenta | Tecla | O que faz |
|---|---|---|
| **Seleção** | Esc | O comportamento normal: mover, aparar, arrastar títulos e músicas (também entre as trilhas A2–A4). |
| **Intervalo** | – | Arrastar sobre qualquer trilha seleciona um trecho (o antigo botão *Selecionar*). |
| **Navalha** | X | Uma linha vermelha mostra onde vai cortar; o clique corta o clipe de vídeo ou a música naquele ponto. **Shift+clique** corta todas as trilhas no mesmo instante. Fotos não são cortadas. |
| **Espaçador** | M | Arraste para empurrar **toda a música depois do ponteiro** (e os marcadores) para frente ou para trás. Com **Ctrl**, só a trilha de música sob o ponteiro. Não deixa uma música passar por cima da anterior. |
| **Ondulação** (ripple) | – | Arrastar a borda de um slide (ou de uma transição) muda a duração e **a música e os marcadores depois dela acompanham**. Na borda de uma música, as partes seguintes da mesma trilha acompanham. |
| **Rolagem** (roll) | – | Arraste o corte entre dois slides vizinhos (ou entre duas partes de música encostadas): um fica maior e o outro menor, a **duração total não muda**. Em clipes, o ponto de entrada do segundo acompanha. |
| **Deslizar** (slip) | – | Arraste um clipe de vídeo (ou uma parte de música) para escolher **que trecho do arquivo toca**, sem mudar o lugar nem a duração. A miniatura é refeita ao soltar. |

- **Ímã:** com ele ligado (padrão), ao arrastar as bordas grudam no início, nas bordas dos slides, títulos e músicas, no instante marcado e nos marcadores; uma linha branca mostra onde grudou.
- **Marcadores:** **G** (ou o botão *Marcador*) põe ou tira um marcador no instante marcado. Clique com o botão direito no marcador, na régua, para dar um nome, ir até ele ou apagá-lo; clicando com o botão direito em um lugar vazio da régua aparece *Adicionar marcador aqui*. **Ctrl+Esquerda/Direita** pula de marcador em marcador.
- **Zona (I / O):** **I** marca o início e **O** o fim de uma zona a partir do instante marcado (ela fica até você apertar **Esc**). **Z** *retira* a zona (apaga e deixa o espaço, como o *Apagar*). **Shift+X** *extrai* a zona: tira o trecho de **todas** as trilhas destravadas e puxa o que vem depois para a esquerda — músicas são cortadas, clipes perdem aquele trecho, fotos ficam mais curtas (mínimo 0,5 s) e slides que estavam inteiros dentro da zona são apagados.
- **Shift+Delete** em uma música selecionada apaga a parte e fecha o espaço na trilha dela.
- **Prévia sem travar:** o som da prévia é preparado em segundo plano (na barra de status aparece *Preparando o som da prévia...*) e o relógio só começa quando ele está pronto; se nada mudou, o mesmo som é reaproveitado e a prévia começa na hora. Os quadros da prévia são desenhados no tamanho da área de prévia (transições como as *Cinematic* ficam bem mais leves). A próxima foto é carregada enquanto o slide atual toca e o clipe de vídeo começa a ser lido durante a transição, então a troca de slide não para mais a reprodução.
- **Navegação:** Home/End (início/fim), Esquerda/Direita (um quadro), Shift+Esquerda/Direita (um segundo), Alt+Esquerda/Direita ou Cima/Baixo (ponto de edição anterior/seguinte), + e − (zoom). **Shift+R** também divide no instante marcado (atalho do Kdenlive); **S** continua dividindo como antes.

## 11. Propriedades (formato do vídeo)

Escolha **onde vai publicar** e o Photeko ajusta formato, tamanho, quadros por segundo e qualidade:
YouTube Full HD e 4K, Reels/TikTok/Shorts (9:16), status do WhatsApp e Stories, feed do Instagram (4:5), post quadrado (1:1),
aula ou apresentação (HD 720p), Web/Moodle/Wikipédia (WebM), e-mail ou chat (480p), DVD (VOB, PAL 4:3) ou personalizado.
Opções:
- **Fundo desfocado para fotos que não preenchem o quadro** (no lugar das barras pretas).
- **Normalizar o volume do áudio** (cerca de -16 LUFS, como as plataformas fazem).
- **Terminar a apresentação com um slide em branco.**
- **Avançado:** formato (MP4 H.264, WebM VP9, MP4 H.265 e os antigos), tamanho, quadros por segundo e qualidade.

## 12. Exportar

**Exportar** abre a janela com o nome do arquivo (com a pasta), um resumo do vídeo e a barra de progresso. Você pode pausar ou cancelar.
Ao terminar, **Mostrar na pasta** abre o local do arquivo. Vídeos 4K e transições lentas demoram mais.

- **Exportar legendas (.srt)** (menu ☰): o texto de cada slide vira uma legenda com o tempo certo, para YouTube, Moodle e acessibilidade.
- **Salvar imagem:** salva os slides selecionados (ou todos) como PNG ou JPEG, no tamanho do projeto ou em dobro (2×), já com template,
  texto e logotipo. Ótimo para posts, capas e miniaturas.
- **Só a zona marcada (I/O):** quando há uma zona marcada na linha do tempo (teclas **I** e **O**, ou arrastando na régua), a janela
  de exportação oferece exportar só esse trecho, com o som certo. Bom para mandar um pedaço, um teaser ou um corte para revisão.
- **Exportar GIF animado...** (menu ☰ → *Apresentação de slides*): faz um GIF sem som a partir do projeto, com largura de 320 a
  800 pixels e de 10 a 20 quadros por segundo, com paleta de cores otimizada. GIFs ficam grandes depressa: marque poucos
  segundos com I e O (a opção da zona já vem ligada para GIFs).
- **Salvar a capa (quadro marcado)...** (menu ☰ → *Apresentação de slides*): salva o quadro do tempo marcado na régua, exatamente
  como sai no vídeo (o quadro certo do clipe, títulos e logos daquele instante), em JPEG ou PNG, no tamanho do projeto, com
  1280 de largura (miniatura do YouTube) ou em dobro.

## 13. Atalhos úteis

| Atalho | Ação |
|---|---|
| Ctrl+N / Ctrl+O / Ctrl+S | Novo / Abrir / Salvar |
| Ctrl+W | Fechar a apresentação |
| Ctrl+Enter | Exportar o vídeo |
| Ctrl+P | Propriedades do vídeo |
| Ctrl+? | Lista de atalhos (menu ☰ → *Ajuda* → *Atalhos do teclado*) |
| Espaço | Tocar / pausar a prévia com música (continua de onde parou) |
| J / K / L | Voltar 5 s / pausar / tocar |
| Delete | Excluir os slides selecionados |
| Ctrl+A / Ctrl+Shift+A | Selecionar tudo / desmarcar |
| Ctrl+X, Ctrl+C, Ctrl+V | Recortar, copiar e colar slides |
| Ctrl+F, Ctrl+U, Ctrl+R | Espelhar, girar à esquerda, girar à direita |
| F11 | Tela cheia |
| Ctrl + roda do mouse (linha do tempo) | Zoom |
| Ctrl+Z / Ctrl+Y | Desfazer / refazer |

Na linha do tempo (depois de clicar nela): **X** Navalha, **M** Espaçador, **Esc** Seleção, **S** ou **Shift+R** Dividir, **Delete** Apagar, **Shift+Delete** apagar e fechar o espaço, **G** marcador, **I/O** zona, **Z** retirar zona, **Shift+X** extrair zona, **Ctrl+←/→** marcadores, **Alt+←/→** pontos de edição, **Home/End**, **←/→** um quadro, **+/−** zoom (veja a seção 10).

Alguns atalhos acima vêm do Imagination e ainda não foram todos testados no Photeko com GTK 4.

## 14. Problemas comuns

- **O Photeko fechou sozinho ou faltou luz:** enquanto há mudanças não salvas, uma cópia é gravada a cada minuto em
  `~/.local/share/photeko/recovery`. Na próxima vez que abrir o Photeko, ele pergunta se você quer recuperar o trabalho
  (com a hora da cópia). Ao recuperar, o projeto fica marcado como não salvo: salve-o. A cópia é apagada quando o
  projeto é salvo, fechado ou quando o Photeko é fechado normalmente.
- **Não aparecem transições:** abra a aba *Mensagens*. Quase sempre falta executar `sudo make install`.
- **O vídeo exportado não tem som dos clipes:** o clipe precisa ter áudio e *Usar o som do próprio clipe* deve estar marcado.
- **Desfoque automático não funciona:** execute `photeko-setup-blur` (precisa de internet).
- **Prévia sem som:** a prévia toca o som com o `ffplay`, que vem com o `ffmpeg` (ou, na falta dele, com o `play` do SoX). Confira se o `ffmpeg` está instalado.
- **Fontes:** *Anton* e *Archivo Black* (Google Fonts) combinam bem com os templates. Sem elas, usa-se uma fonte parecida do sistema.

## 15. Créditos

O Photeko é desenvolvido por **Marcelo Pires** (https://github.com/marcelopires31): a versão em GTK 4 e as novidades
(linha do tempo, clipes, títulos em camadas, logos, transições cinematográficas, pacotes de efeitos e exportação) são
dele. O Photeko é baseado no **Imagination 3.6**, de Giuseppe Torelli e colaboradores, sob a GNU GPL (arquivo `COPYING`).
