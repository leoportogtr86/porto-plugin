# Amplificadores e gabinetes internos

Pesquisa consultada em 30/11/2026. Os esquemas abaixo foram abertos e
inspecionados visualmente. São desenhos originais digitalizados, salvo o
Dumble, que é uma reconstrução comunitária. Os PDFs de trabalho ficam em
`build/amp-research/`, ignorado pelo Git; não integram o pacote distribuído.

## Banco de onze amplificadores

`AmpBank` implementa estudos reduzidos de topologia. Os nomes identificam as
referências; não indicam produto oficial, captura NAM ou equivalência medida.

| Opção | Esquema consultado | Topologia usada como referência |
| --- | --- | --- |
| Fender Champ 5F1 | [5F1, desenho Fender](https://cdn.shopify.com/s/files/1/2325/2729/files/Champ-5F1-Schematic.pdf) | Duas seções de 12AX7 e saída single-ended 6V6; acoplamento de 22 nF e cátodo de 1,5 kΩ/25 µF |
| Fender Deluxe 5E3 | [5E3, desenho Fender](https://cdn.shopify.com/s/files/1/2325/2729/files/Deluxe-5E3-schematic.pdf) | Entrada 12AY7, inversor cathodyne e par 6V6; acoplamento de 100 nF e ausência de realimentação global |
| Fender Bassman 5F6-A | [5F6-A, desenho Fender](https://cdn.shopify.com/s/files/1/2325/2729/files/Bassman-5F6-A-Schematic.pdf) | Cathode follower, tone stack TMB, inversor long-tailed pair e realimentação/presença |
| Fender Twin Reverb AB763 | [AB763, desenho Fender](https://cdn.shopify.com/s/files/1/2325/2729/files/Twin-Reverb-AB763-schematic.pdf) | Tone stack anterior ao segundo estágio, inversor 12AT7 e quatro 6L6 |
| Fender Princeton AA1164 | [AA1164, desenho Fender](https://cdn.shopify.com/s/files/1/2325/2729/files/Princeton-Reverb-AA1164-schematic.pdf) | Pré Fender com tone stack e inversor cathodyne alimentando duas 6V6 |
| Marshall JTM45 | [JTM45 Lead/Trem, desenho Marshall](https://www.thetubestore.com/lib/thetubestore/schematics/Marshall/Marshall-JTM45-Lead-45W-Schematic.pdf) | Canal de instrumento do circuito 1961/1962/1987T: ECC83, follower e par KT66 |
| Marshall Plexi 1959 | [1959, coletânea de desenhos Marshall](https://www.thetubestore.com/lib/thetubestore/schematics/Marshall/Marshall-JMP-Superlead-100W-1959-Schematic.pdf) | Canal brilhante do Mark II, julho de 1970: cátodo de 2,7 kΩ/0,68 µF e saída EL34 |
| Marshall JCM800 2203 | [2203-01, desenho Marshall, revisão 2003](https://schematicsonline.com/wp-content/uploads/2022/12/Marshall_marshall_2203_reissue.pdf) | Entrada high, três estágios de ganho antes do follower, estágio frio sem bypass e master volume |
| Vox AC15 EF86 | [AC15 No.2 OS/005, Jennings, 1959](https://www.thetubestore.com/lib/thetubestore/schematics/Vox/Vox-AC15-1959-Schematic.pdf) | Canal com pentodo EF86, acoplamento de 10 nF, inversor e par EL84 com polarização de cátodo |
| Vox AC30 Top Boost | [AC30 Top Boost, desenho Vox, 1986](https://www.thetubestore.com/lib/thetubestore/schematics/Vox/Vox-AC30-1986-Schematic.pdf) | Canal Brilliant/Top Boost com ganho adicional, follower, corte de agudos e quatro EL84 |
| Dumble ODS #124 | [#124, Skyline 1988, reconstrução rev.1.7](https://thesubjectmatter.com/dumblearchive/Dumble%20%230124/dumble_124_schematic_172.pdf) | Dois estágios Clean seguidos pelos dois estágios OD, tone stack Skyline e saída 6L6 |

O [registro dos autores no Amp Garage](https://ampgarage.com/forum/viewtopic.php?t=5719)
explica a origem comunitária do esquema #124: fotografias, esboços e revisões.
A referência escolhida é a versão com atualização Skyline de 1988. Não se
atribui esse desenho ao fabricante nem se generaliza o resultado para todas
as unidades Dumble. O DSP representa somente a cadeia de instrumento com OD;
FET, Rock/Jazz, PAB e relés individuais não foram implementados.

## Como os esquemas viram DSP

Os pares RC de acoplamento e bypass de cátodo alimentam filtros de primeira
ordem com `fc = 1 / (2πRC)`. Cada perfil define número de estágios, filtragem,
assimetria, compressão dependente do envelope e resposta de agudos/médios.
As tabelas de `AmpBank.cpp` separam esses valores dos ganhos/bias/sag ajustados
para o estudo. O cátodo de 5 µF do perfil ODS aproxima os 4,7 µF do setor OD.
Resistências/capacitâncias de um estágio representativo são reutilizadas nos
outros: não há resolução de todas as malhas, impedâncias ou pontos de operação.

A não linearidade é racional e assimétrica; não resolve curvas de válvulas.
Inversor, potência, retificação e realimentação são colapsados em controles
reduzidos de ganho, compressão e voicing, sem simular transformadores.
Tone stacks passivos são aproximados por voicing fixo e pela EQ ativa de três
bandas do host, sem reproduzir a interação dos potenciômetros originais.
Graves/Médios/Agudos e Presença são oferecidos também nos modelos cujos
amplificadores físicos não possuem esses controles. Reverb/tremolo originais
não fazem parte dos amps: use os módulos próprios do Retro Board.

Todos os perfis usam interpolação/decimação FIR 4×, 129 taps, com atraso de
32 amostras no ramo interno (0,67 ms em 48 kHz). Trocas fazem crossfade de
20 ms entre duas vozes fixas; uma nova seleção durante o crossfade aguarda sua
conclusão. Coeficientes, ganhos e filtros são preparados com callback parado.
Não há alocação, destruição ou cálculo de coeficientes no processamento.
Oversampling reduz aliasing e não o elimina. Não há calibração contra áudio
capturado, simulação SPICE de referência ou teste de fidelidade concluído.

| Controle compartilhado | Faixa | Padrão |
| --- | --- | --- |
| Gain | 0–10; posição normalizada, não dB | 4 |
| Graves / Médios / Agudos | −12 a +12 dB | 0 dB |
| Presença | 0–10, banda superior do perfil | 5 |
| Master | −24 a 0 dB | −6 dB |

A seleção inicial é Twin Reverb, com o bloco **desligado**. Ativar Amp interno
substitui ambos os NAM e suas EQs; os arquivos e bypasses anteriores ficam
guardados. Desligar restaura o caminho NAM, ou passagem direta se não houver
arquivos. Os ramos internos suspendem o processamento quando fora do sinal e sem
crossfade, retendo seus históricos. Os NAM continuam atualizados enquanto
o amp interno está selecionado;
a seleção não economiza sua CPU. A EQ própria do amp interno é independente
da EQ do editor NAM. Os ajustes internos são compartilhados pelos onze perfis
nesta versão e não persistem ao fechar o aplicativo.

O caminho NAM conserva seu atraso anterior. Não há compensação dos 32 samples
do amp interno durante a troca de fonte, nem do atraso específico de NAM/IR;
o crossfade pode produzir interferência de fase temporária. O Experimental
substitui também o amp interno e o gabinete, preservando as escolhas anteriores.

## Seis gabinetes algorítmicos

As opções de cab não foram derivadas dos esquemas elétricos dos amps e não
são IRs medidas. São perfis originais de filtragem, inspirados em formatos de
caixa/falante; não modelam posicionamento de microfone ou marcas de falantes.

| Opção | Passa-altas (2 estágios) | Corte nominal de agudos (4 estágios) | Ressonância / destaque / vale |
| --- | --- | --- | --- |
| 1×8 Tweed | 105 Hz | 4,2 kHz | 150 / 2700 / 700 Hz |
| 1×12 Americano | 75 Hz | 5,2 kHz | 115 / 3000 / 650 Hz |
| 2×12 Aberto | 70 Hz | 5,8 kHz | 110 / 2600 / 800 Hz |
| 4×10 Tweed | 65 Hz | 4,8 kHz | 90 / 2400 / 500 Hz |
| 2×12 Britânico | 80 Hz | 5,1 kHz | 125 / 2100 / 900 Hz |
| 4×12 Britânico | 85 Hz | 4,3 kHz | 120 / 1800 / 700 Hz |

Brilho varia de 0 a 1 (padrão 0,5), deslocando o corte de agudos entre 65% e
135% do nominal, limitado a 40% da taxa. Nível vai de −24 a 0 dB (−3 dB).
Os três picos/vales são biquads fixos; coeficientes são calculados em `prepare()`.
As seis vozes conservam históricos, com crossfade de seleção, bypass e ajustes
em 20 ms. Filtros alteram a fase, sem lookahead nem atraso adicional de bloco.

O seletor do bloco Gabinete alterna **IR WAV carregada** e os seis perfis.
O botão Ativo/Bypass vale para a fonte escolhida. O modo inicial continua IR,
em bypass. A IR carregada é preservada ao escolher um cab interno; as fontes
são processadas em paralelo e misturadas suavemente, sem aplicar ambas em série.
O mesmo perfil atende L/R, com estados independentes. O clamp ±32 dos estágios
é contenção de falhas; o clamp final ±1 continua sendo clipping, não limiter.

## Validação pendente

Os testes verificam diferenças entre modelos, efeito dos controles, silêncio,
extremos, continuidade, restauração NAM/IR e ausência de alocação nos caminhos
exercitados. Ainda faltam comparação musical/medida, perfil de CPU em hardware,
interação amp/cab e validação prolongada conforme [audio-validation.md](audio-validation.md).
