# XMixing

Mixagem automática dentro do Ableton. O VST3 vai em cada canal e na Master, ouve o drop e acerta volume, EQ, dinâmica e espaço entre os canais.

![XMixing](site/assets/tela.png)

**[Página e downloads](https://rafabios.github.io/ableton-xmixing/)** · [Todas as versões](https://github.com/rafabios/ableton-xmixing/releases)

## Instalar

O pacote traz o VST3. Windows 10 ou 11, 64 bits. macOS e Linux não têm pacote.

1. Baixe o ZIP do VST3 na [última versão](https://github.com/rafabios/ableton-xmixing/releases/latest) e extraia.
2. Feche o Ableton e copie `XMixing.vst3` para `C:\Program Files\Common Files\VST3`.
3. No Ableton, em Preferências, Plug-Ins, ligue a pasta de sistema VST3 e procure por Vemcompy Labs, XMixing.

O pacote não tem assinatura digital, então o Windows pode mostrar um aviso. As versões 0.x são de teste: guarde uma cópia do projeto antes de usar.

## Usar no Ableton

1. Coloque o XMixing como **último efeito** de cada canal ou grupo. Use no canal ou no grupo dele, nunca nos dois.
2. Coloque outro XMixing na Master, antes do XMaster. Se ele não virar **Central** sozinho, mude no canto superior direito. Só pode haver uma Central.
3. Deixe os faders em 0 dB. O plugin fica antes do fader, então mexer no fader muda o equilíbrio calculado.
4. Escolha o **Estilo** na Central: quatro de psytrance, Techno, Melodic house / techno, House / tech house, EDM / big room, Trance, Drum and bass ou Dubstep / bass. Depois toque o drop e aperte **MIXAR**, na Central ou em qualquer canal. A Central ouve 20 segundos com som (silêncio não conta).
5. Pistas que não tocam no drop ficam marcadas como sem som. Toque outra parte, como o break, e aperte **+ Outro trecho**: ele mixa só as que faltam e mantém o resto.
6. Confira o **tipo** de cada canal na tabela. Ao lado, escolha o **preset** daquele tipo (por exemplo, Mais peso no kick), na Central ou na janela do canal. O preset muda a receita e o MIXAR continua corrigindo o canal pelo som dele. Trocar o tipo, o preset ou um controle refaz o mix sozinho.
7. Use **Seu ajuste** para o gosto pessoal e compare com **Antes**, **Depois** e **Mesmo volume**. Esses botões não afetam o export.
8. Clique em um canal da tabela para ver o antes e depois dele e o motivo de cada mudança. **Ver a mix** volta ao resumo.

Se o nome da pista não aparecer, dê duplo clique para escrever. O nome ajuda a reconhecer o tipo.

## O que ele faz

Em cada canal, nesta ordem, tudo sem latência:

- **Corte de grave**, conforme o tipo. No kick e no baixo é só o subsônico (25 e 28 Hz).
- **EQ de 8 bandas:** corrige o timbre pelo tipo (por exemplo, limpa a caixa do kick em 230 Hz) e abre espaço para o canal mais importante.
- **Compressão e punch**, com o limiar acertado pelo som do canal para a redução ficar perto do esperado (de 1 a 5 dB nos trechos fortes, conforme o tipo). O kick não é comprimido, para não trocar corpo por estalo.
- **Saturação** com harmônicos pares e ímpares, sem aliasing audível.
- **Grave em mono e largura.**
- **Volume:** distância do kick em LU, medida depois de todo o processamento. No kick, a compensação é pelo peso (40 a 125 Hz), e o baixo fica abaixo dele em RMS (3 dB no psytrance; muda com o estilo).
- **Pump:** abaixa na batida, pelo tempo do projeto, só enquanto o kick toca. Em Drum and bass e Dubstep / bass, segue o padrão de kick ouvido no MIXAR; nos outros estilos, cai em toda batida.

A mix sai baixa de propósito: a **Folga** ajusta o pico da soma e quem sobe o volume é o XMaster. **Mesmo volume** liga sozinho no primeiro MIXAR, para a comparação ser justa. O **Caráter**, na Central, dosa EQ de timbre, saturação, compressão e punch de todos os canais.

## Mexer em um canal

A janela do canal mostra o espectro de antes e depois, a curva do EQ e a lista do que foi feito, com o motivo. Arraste os pontos ou gire os knobs: o seu ajuste vale em cima do automático, e o volume do canal é compensado sozinho. No anel de luzes do knob, verde é o automático e branco é onde você mexeu, e duplo clique volta ao automático. **Antes** e **Depois** comparam só esse canal, no mesmo volume.

## Mudar os alvos

Todos os valores por tipo, por preset e por estilo estão em `src/core/Targets.h`, com a origem de cada um (publicado, medido ou estimado). Os volumes por canal de cada estilo são estimativas, para ajustar de ouvido.

## Visual

`src/ui/XTheme.h` desenha o aparelho: caixa de madeira, painéis de metal, visores, knobs, botões e luzes. O verde é a única cor de destaque; o vermelho só acende quando passa de 0 dB. As fontes (Barlow e JetBrains Mono, licença OFL) vão dentro do plugin e estão em `src/ui/fonts`. Os textos das explicações ficam em `src/core/Explain.h`.

## Limites

- Os canais e a Central só se enxergam se o host carregar todos no mesmo processo.
- Fora de Drum and bass e Dubstep / bass, o pump supõe kick em todas as batidas. Depois de um break, a primeira batida pode sair sem pump. Plugins com muita latência antes do XMixing podem deslocar o pump.
- O trecho ouvido não é salvo. Depois de reabrir o projeto, o mix volta igual, mas trocar um controle recalcula sem refazer a folga até você mixar de novo.

## Compilar

No Windows, com Visual Studio Build Tools e CMake, feche o Ableton e rode `./Build.ps1`. O CMake baixa o JUCE 9.0.4, de um commit fixo e conferido por SHA-256. O script compila em Release e roda os testes.

VST3: `build/XMixing_artefacts/Release/VST3/XMixing.vst3`

Depois, `./packaging/Package.ps1` monta os ZIPs em `dist/`.

## Versões

O GitHub Actions compila, testa e empacota a cada mudança na `main`. Quando o número em `project(XMixing VERSION ...)`, no `CMakeLists.txt`, muda, ele publica essa versão nos downloads. A página fica em `site/`.

## Licença

[AGPL-3.0](LICENSE). Quem distribuir uma versão modificada precisa oferecer o código dela sob a mesma licença. O projeto usa o [JUCE](https://juce.com) na modalidade AGPLv3 e o VST3 SDK (MIT). As fontes Barlow e JetBrains Mono são OFL, com as licenças em `src/ui/fonts`.

Ableton é marca da Ableton AG e VST é marca da Steinberg Media Technologies GmbH. Este projeto não tem ligação com elas.
