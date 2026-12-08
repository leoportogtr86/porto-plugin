# Arquitetura

## Fluxo de sinal

Aplicativo standalone macOS, com entrada mono e saída estéreo por dois NAM paralelos:

```text
Instrumento → interface / Core Audio → callback JUCE
  → ganho de entrada → NoiseGate → DriveBank (4×) → divisão da mesma entrada em L/R
  → Amp interno OU (NAM L / NAM R → EQ de 3 bandas por canal)
  → cab algorítmico OU IR mono por canal
  → seleção normal / Experimental (sinal pós-drive, sem amps/EQ tonal/cab)
  → EQ selecionável por canal → FX 1 por canal → FX 2 por canal → delay por canal → reverb por canal
  → ganho de saída → clamp ±1 por canal → saídas L/R
```

| Parte | Responsabilidade | Dependências |
| --- | --- | --- |
| `src/dsp` | Ganhos, drives, EQs, delay, reverb, suavização e contenção | C++20 padrão |
| `apps/standalone/audio` | Inferência NAM/A2 e convolução de IR | NAM Core/Eigen; sem JUCE |
| `apps/standalone` | UI, dispositivos, buffers, publicação de parâmetros | JUCE, DSP e adaptador NAM |
| `tests` | Verificações determinísticas offline | DSP; testes NAM somente no preset macOS |

O núcleo `Pedalboard` conserva o protótipo `tanh` original e seus testes.
No aplicativo, seu caminho de drive é desativado: as funções separadas de
pré/pós-processamento fornecem ganho de entrada e saída, e o `DriveBank`
executa o pedal escolhido. O ganho final e o clamp vêm após NAM, EQs, IR, delay e reverb.

## Contrato de tempo real

A UI publica escalares por atômicos lock-free. O callback lê uma vez por
bloco os parâmetros de cada módulo e o DSP suaviza mudanças por amostra.
Controles independentes não formam uma transação de preset. O estado de
filtros, oversampling, redes neurais e suavizadores pertence ao áudio.

Não há alocação, desalocação, arquivo, log, espera, UI ou mutex no caminho de
processamento do host. Buffers e tabelas são fixos ou preparados antes de
processar. `audioDeviceAboutToStart()` prepara ganhos, drives, NAM/IR, EQs, delay e reverb
com o callback parado, inclusive em alterações de dispositivo/taxa/buffer.

Todos os canais de saída são preenchidos. Entrada selecionada nula ou
inexistente força silêncio na saída, mesmo com NAM que gera bias/ruído.
Entradas não finitas viram zero. O monitoramento inicia desligado e usa uma
transição exponencial de 20 ms. A troca de entrada ainda é imediata.

A UI lê picos e estados via atômicos em timer de 20 Hz. Medidores mostram
entrada antes do ganho e saída após volume/monitoramento. Não medem latência.

## Gate, afinador e MIDI

`NoiseGate` fica após o ganho de entrada e antes do DriveBank. Limiar de abertura
−90 a −10 dBFS de pico (padrão −55), fechamento 6 dB abaixo; detector com ataque
1 ms e retorno 10 ms. Ataque do ganho: 0,5–20 ms (2); hold: 0–200 ms (30);
release: 10–500 ms (120). Envelope e ganho pertencem ao áudio. Limiares/constantes
são tabelados em `prepare()`. Automação e bypass suavizam em 20 ms; hold conta
amostras abaixo do limiar inferior. Bypass inicia ativo, passa seco sem atraso
e conserva o detector. O gate não corta caudas dos estágios posteriores e não
remove ruído criado por NAM/drives depois dele. UI recebe ganho/estado por atômicos.

`TunerCapture` lê o canal mono limpo, antes do ganho/gate e independentemente
do monitoramento. Dois passa-baixas de 1,8 kHz precedem decimação inteira para
até 12 kHz. A cada 4096 amostras publica frame, taxa efetiva e geração em fila
SPSC fixa, com três frames úteis. Fila cheia descarta o frame novo; não bloqueia.
`prepare()` não reinicia índices do consumidor: muda geração, e a UI ignora
frames antigos. Em 48 kHz, a janela leva aproximadamente 341 ms; em 8 kHz,
512 ms. Não é lookahead nem latência do caminho audível.

`PitchDetector` calcula diferença normalizada e mínimo local para sinal
monofônico de 30–1200 Hz, com refinamento de período por interpolação cúbica.
Análise ocorre no timer da UI, fora do áudio; só o sinal/cópia do frame passa
pelo callback. Silêncio, DC, NaN/Inf e frames sem periodicidade suficiente são
recusados. Nota/oitava/cents usam A4 ajustável 430–450 Hz (440). Não analisa
acordes. A indicação é limpa após falta de frames, áudio parado ou afinador
desligado. Janela/limiares limitam resposta a ataques muito curtos e sinais fracos.

O afinador começa desligado, com Silenciar ao afinar marcado. Seu mute é
aplicado na saída completa L/R, incluindo caudas, pela rampa de monitoramento
existente (20 ms). Ativar não altera o estado salvo de Ouvir instrumento;
ao desligar o afinador, o monitoramento volta ao estado anterior. Mute não
desliga a captura nem prepara/reconfigura o dispositivo.

MIDI usa uma única entrada JUCE explicitamente selecionada; inicia desligado.
Seu callback copia somente mensagens CC/NoteOn/NoteOff de três bytes para uma
fila SPSC fixa de 255 eventos úteis. Nenhuma UI, atômico de áudio ou arquivo é
alterado nessa thread. O timer consome no máximo 255 eventos por ciclo e
publica mudanças pelos mesmos controles/atômicos usados pelo mouse. Resolução
temporal de controle é até um ciclo de UI (~50 ms), sem agendamento por amostra.

`MidiControl` é C++ padrão em `src/control`: filtra canal (omni ou 1–16), resolve
mapeamentos, mantém bordas por canal e traduz CC/notas. CC20–29 controlam Gate,
Drive, FX1, FX2, Delay, Reverb, Experimental, Afinador, Amp interno e Gabinete;
CC7 mapeia volume de −60 a 0 dB. Alternar por pressão age na borda ≥64 para CC;
Seguir valor CC aplica estado on/off aos controles latched. Notas alternam na
pressão e liberam com NoteOff ou NoteOn de velocity zero. Repetições pressionadas
não alternam novamente. Volume exige CC. Aprender consome o gesto sem acionar
o efeito e remove atribuição conflitante; Restaurar mapa recupera os padrões.

Lista MIDI é atualizada pela UI a cada 2 s ou manualmente. Desconexão fecha a
entrada e exige nova seleção; canal/modo/troca de dispositivo limpam bordas.
Overflow sinaliza perda, descarta pendências e limpa bordas para não prender um
footswitch. Mensagens novas serão tratadas no próximo timer. Botões desabilitados
pela UI (por exemplo amp interno durante Experimental) não aceitam ação MIDI.
Nenhum desses mapas/configurações persiste nesta versão. Hardware MIDI real,
rajadas e reconexão ainda precisam de validação.

## Amp e gabinete internos

[amp-models.md](amp-models.md) registra os onze esquemas, sua procedência,
reduções DSP, seis cabs algorítmicos, controles e limites de fidelidade.
`ModelChain` calcula AmpBank em paralelo ao NAM/EQ e mistura fontes em 20 ms.
Depois calcula CabinetBank em paralelo à IR, sem encadear fontes alternativas.
NAM/IR permanecem atualizados e os arquivos/bypasses são preservados. Os ramos
internos suspendem processamento quando não selecionados e sem crossfade,
retendo históricos; a decisão é por amostra para independer do tamanho do bloco.
Com amp interno, ambos os canais são processados mesmo havendo um único NAM
carregado; sem amp interno, conserva-se a regra de um NAM alimentando L+R.
O Experimental substitui o resultado completo dos amps/cabs, inclusive internos.

AmpBank tem oversampling FIR 4× e 32 amostras de atraso no ramo interno.
Não acrescenta esse atraso ao caminho NAM quando desligado. Somado ao drive,
o ramo interno tem 64 amostras fixas (1,33 ms em 48 kHz), além de filtros e
interface. Não há compensação entre fontes durante crossfade. Cabs não têm
lookahead/bloco de atraso, mas introduzem fase dependente de frequência.
Esses atrasos teóricos não constituem medição da latência física total.

## Ganhos e drives

| Controle | Faixa | Padrão |
| --- | --- | --- |
| Ganho de entrada | −60 a +24 dB | 0 dB |
| Ganho de saída | −60 a 0 dB | −12 dB |
| Knobs do pedal selecionado | posição 0 a 10 | 5 |
| Bypass do drive | só DriveBank; ganhos e demais módulos ativos | desligado |

Ganhos usam suavização exponencial de 20 ms. `DriveBank` implementa dez
aproximações de circuitos: [pesquisa e controles](drive-models.md). Tabelas de
coeficientes e ganhos são calculadas em `prepare()`. A solução de diodos usa
número fixo de iterações. Há oversampling 4× com filtros FIR fixos de 129 taps.
O caminho seco tem atraso compensado de 32 amostras, inclusive em bypass.
Mudanças de modelo e de modo fazem crossfade de 20 ms entre vozes pré-alocadas.

O clamp final ±1 é clipping, não limiter. Os modelos intermediários NAM/IR
sanitizam NaN/Inf e contêm níveis em ±32; proteções não controlam volume físico.

## EQ do amplificador

A EQ fica depois do NAM e antes da IR, inclusive sem modelo NAM carregado.
O bypass do amplificador desativa NAM e leva a EQ à resposta neutra de forma
suavizada; o histórico de processamento continua sendo atualizado.

| Controle | Filtro | Frequência | Faixa / padrão |
| --- | --- | --- | --- |
| Graves | low shelf, S = 1 | 120 Hz | −12 a +12 dB / 0 dB |
| Médios | peaking, Q = 0,7 | 750 Hz | −12 a +12 dB / 0 dB |
| Agudos | high shelf, S = 1 | 4 kHz | −12 a +12 dB / 0 dB |

`ToneEQ` é C++20 puro. Usa biquads em precisão dupla conforme as fórmulas
[RBJ/W3C](https://www.w3.org/TR/audio-eq-cookbook/). `prepare()` calcula tabelas
de coeficientes a cada 0,1 dB; o áudio somente seleciona e suaviza os coeficientes
em 20 ms. Não há trigonometria ou cálculo de coeficientes no processamento.
Em taxas muito baixas, frequências são limitadas a 40% da taxa de amostragem.
Não há lookahead ou atraso de bloco na EQ; filtros introduzem fase dependente
de frequência. Os controles são uma EQ pós-modelo, não substitutos dos knobs
físicos do amplificador capturado.

## EQ selecionável pós-gabinete

`GraphicEQ` fornece modos de 3, 7, 15 e 31 bandas fixas, todos com ganho de
−12 a +12 dB (resolução interna 0,1 dB, padrão 0 dB). O modo básico usa filtros
peaking largos em 100 Hz, 1 kHz e 10 kHz (Q = 0,5). Os outros modos usam Q
1,0 / 2,1 / 4,3; 15 e 31 bandas cobrem aproximadamente 2/3 e 1/3 de oitava.
As frequências nominais são expostas por `frequency()`; cada centro é limitado
a 40% da taxa quando necessário, portanto bandas superiores podem coincidir
em taxas baixas. A EQ do amplificador continua independente.

Biquads em precisão dupla usam tabelas calculadas em `prepare()`. Coeficientes,
bypass e seleção de modo transitam com constante de 20 ms; os quatro bancos
continuam processando para manter históricos durante a troca. Isso tem custo
de CPU a validar em hardware. Os ganhos de cada modo são guardados na UI
somente durante a sessão. A preparação/reabertura de áudio limpa os históricos.
Não há lookahead ou atraso de bloco; os filtros alteram a fase. Valores de
entrada/saída são sanitizados e contidos em ±32 antes da contenção final ±1.

## Delay e reverb

`Ambience` é C++20 puro e executa delay → reverb após IR e EQ selecionável,
antes do ganho final. Assim as repetições recebem a mesma ambiência, sem
passar novamente pela saturação do amplificador. Cada canal tem uma instância independente, com controles compartilhados, preservando a separação L/R.

| Controle | Faixa | Padrão Digital / Room |
| --- | --- | --- |
| Tempo do delay | 20–2000 ms | 350 ms |
| Feedback do delay | 0–0,85 | 0,35 |
| Mix do delay | 0–1 | 0,25 |
| Cor (Analógico) | 0–1, corte de 400 Hz a 10 kHz, limitado a 40% da taxa | 0,5 |
| Taps (Multi-tap) | 0–1, nível relativo dos taps intermediários | 0,5 |
| Decaimento do reverb | 0,2–10 s, T60 nominal nas baixas frequências | 2 s |
| Abafamento do reverb | 0–1, maior absorve mais agudos | 0,5 |
| Mix do reverb | 0–1 | 0,2 |
| Pré-delay | 0–200 ms | 0 ms |
| Difusão | 0–1, ganho allpass mapeado para 0,2–0,8 | 0,5 |
| Ativação de cada módulo | independente | bypass |

Cinco vozes de delay usam buffers circulares de até 2 s com interpolação linear.
Digital conserva repetições limpas. Analógico aplica passa-baixas a cada retorno
e saturação suave `x / (1 + 0,2 |x|)`; coeficientes de Cor em passos de 0,01
são tabelados em `prepare()`. Multi-tap lê 1/3, 2/3 e o tempo completo; soma
`(final + Taps × (primeiro + segundo)) / (1 + 2 × Taps)`, realimentando apenas
o tap final. O tempo de leitura é suavizado; mudanças podem alterar a afinação.

Fita usa a mesma perda de agudos/saturação do Analógico, com leitura modulada
por onda triangular de 0,7 Hz e ±0,8 ms (limitada ao buffer de 2 s). Cor mantém
a mesma faixa; o flutter altera a afinação das repetições. Rítmico combina taps
em 3/4 e no tempo completo, normalizados por `1 + Taps`; apenas o último
realimenta. Ambos iniciam em 350 ms / feedback 0,35 / mix 0,25 / caráter 0,5.

Cada reverb usa quatro combs paralelos com absorção de agudos no feedback.
Room tem tempos de 29,7/37,1/41,1/43,7 ms e dois allpasses; Hall usa
53,1/67,7/73,9/89,3 ms e três allpasses; Plate usa 19,9/23,3/31,7/35,3 ms e
quatro allpasses. Chamber usa 13,7/17,9/23,9/31,1 ms e dois allpasses;
Cathedral usa 97,1/113,9/131,3/149,9 ms e quatro. Chamber inicia com
1,2 s / abafamento 0,45 / pré-delay 5 ms / difusão 0,55; Cathedral com
7 s / 0,55 / 45 ms / 0,8. Primeiras reflexões de Chamber/Cathedral:
13,7/97,1 ms mais pré-delay. São aproximações algorítmicas de caráter, sem modelagem
física ou IR. Não há interação entre canais nem alargamento estéreo artificial. Pré-delay antecede os combs; Difusão ajusta os
allpasses. Tempos inteiros e tabelas de feedback por decaimento (resolução
0,01 s) são calculados em `prepare()`. Hall inicia com 4 s / abafamento 0,5 /
pré-delay 25 ms / difusão 0,65; Plate com 2,5 s / 0,3 / 10 ms / 0,75.
Mix inicial é 0,2 em todos os reverbs; Multi-tap inicia com tempo de 450 ms.

Parâmetros, bypass e pesos de seleção são suavizados por amostra com constante
de 20 ms. As dez vozes são pré-alocadas e continuam processando, mas somente
a selecionada recebe sinal novo. A saída faz crossfade das vozes, sem limpar
buffers ou calcular coeficientes no callback. Vozes recém-selecionadas precisam
formar a cauda; reseleção rápida pode revelar o histórico remanescente. A UI
guarda ajustes por tipo durante a sessão; controles atômicos independentes
não formam uma transação. O custo das dez vozes precisa ser perfilado com hardware.

O mix soma efeito ao sinal direto unitário e pode causar clipping na contenção
final. Bypass silencia caudas suavemente; ao zerar o mix deixa de receber sinal
novo e os históricos decaem. `prepare()` limpa todas as caudas. Não há atraso
adicional no caminho direto. Primeiras reflexões: aproximadamente 29,7 ms
(Room), 53,1 ms (Hall) e 19,9 ms (Plate), mais o pré-delay. A latência física
total continua sem medição.

## FX 1 e FX 2

Dois slots `Modulation` em série após o EQ selecionável e antes da ambiência.
Cada slot tem instâncias independentes em L/R, com controles compartilhados;
nenhum canal é somado ao outro. Entrada mono/dual mono continua dual mono.

| Tipo | Implementação / controles |
| --- | --- |
| Chorus | Seco + delay interpolado de 18 ± 8 × profundidade ms, normalizados por 2 |
| Chorus Ensemble | Seco + dois delays de 14 ± 6 × profundidade e 23 ± 9 × profundidade ms, LFOs em quadratura, soma dividida por 3 |
| Chorus Deep | Seco + delay de 28 ± 16 × profundidade ms, soma dividida por 2 |
| Flanger | Seco + delay de 2,5 ± 2 × profundidade ms, normalizados por 2; feedback 0–0,85 |
| Phaser | Quatro allpasses em série, varredura logarítmica 100–1800 Hz, mistura seco/faseado por 2 |
| Tremolo | Atenuação senoidal entre 1 − profundidade e 1 |
| Vibrato | Somente delay modulado de 10 ± 8 × profundidade ms na voz processada |
| Auto-wah | Bandpass TPT, Q ≈ 0,71, 250–2500 Hz; envelope (ataque 5 ms, retorno 100 ms) e LFO |
| Boost | Ganho limpo 0 a +18 dB, resolução interna 0,1 dB, padrão +6 dB |

Velocidade: 0,1–10 Hz (padrão Chorus 1 Hz); Profundidade: 0–1 (0,5);
Mix: 0–1 (0,5), interpolação entre seco e voz processada. Vibrato inicia com
Mix 1; Tremolo com 4 Hz / profundidade 0,7 / Mix 1; Auto-wah com Mix 1.
Boost expõe somente Ganho e usa Mix 1. Controles de cada tipo são conservados
na sessão e não persistem em disco. Auto-wah usa profundidade também como
sensibilidade do envelope. Frequências são limitadas a 40% da taxa.

Ensemble inicia com 0,7 Hz / profundidade 0,6 / Mix 0,6; Deep com
0,6 Hz / 0,7 / 0,5. São variações mono, preservando dual mono; não criam
alargamento estéreo. Controles, faixas e bypass seguem o Chorus original.

Buffers (50 ms por linha), seno e tabelas de coeficientes/ganho são preparados
com callback parado. Processamento não calcula coeficientes nem aloca memória.
Nove vozes continuam atualizadas; seleção, ganho, controles e bypass suavizam
em 20 ms. Bypass converge para passagem direta exata e não congela históricos;
`prepare()` os limpa. Não há atraso de bloco nem lookahead. Caminho seco e
Boost têm zero atraso adicional; vozes Chorus/Flanger/Vibrato têm os atrasos
indicados. Mix 1 no Vibrato deixa apenas o caminho atrasado. Nenhuma compensação
é aplicada entre os dois slots ou em relação aos caminhos secos.
Sinais não finitos viram zero e são contidos em ±32. Boost não é limiter nem
saturação modelada; dois slots podem somar até +36 dB antes do volume final.
Custo das vozes e resultado musical ainda precisam de validação com hardware.

## Bloco Experimental

`Experimental` cria uma alternativa mono ao caminho NAM + EQ tonal + IR, a
partir do sinal após DriveBank. O callback calcula os dois caminhos e faz
crossfade exponencial de 20 ms, com o mesmo peso em L/R. Em ativação plena,
apenas o ramo Experimental chega aos EQs/FX/ambiência; o NAM e a IR ficam
fora do sinal audível. Os processadores normais continuam atualizados para
preservar históricos e permitir retorno suave. Assim o bypass não economiza
CPU de NAM/IR. Nenhum arquivo, estado de bypass ou propriedade é trocado no
callback. A UI desabilita os botões de ativação NAM/IR e sinaliza Bypass / EXP;
ao desligar, os bypasses guardados voltam automaticamente. Durante a transição,
os dois caminhos são audíveis. O ramo Experimental é copiado em L/R; efeitos
pós-ramo continuam com históricos separados por canal.

| Controle | Faixa / padrão |
| --- | --- |
| Frequência | 20–2000 Hz / 220 Hz |
| Caráter | 0–1 / 0,5 |
| Mix | 0–1 seco/efeito no ramo Experimental / 1 |
| Nível | 0–1 aplicado ao ramo inteiro / 0,5 |
| Ativação | bypass inicial |

Synth mistura seno e serra conforme Caráter, com amplitude seguindo envelope
do instrumento (ataque 5 ms, retorno 100 ms), limitado a 1. Não rastreia pitch.
Ring Mod multiplica entrada pela portadora, com ganho 1–4 pelo Caráter.
Bitcrusher amostra na Frequência escolhida e quantiza entre 12 e 2 bits
(tabela em passos de Caráter de 0,01), contendo a entrada em ±1.
Wavefolder aplica seno a entrada amplificada por 1–21, com modulação de fase
pela portadora; envelope impede auto-oscilação em silêncio inicial.
As quatro vozes são atualizadas e a troca suaviza pesos em 20 ms. Caráter,
Frequência, Mix e Nível são compartilhados entre algoritmos, sem persistência.
Seno, quantização e constantes são preparados fora do callback; não há
alocação/desalocação ou cálculo de coeficientes no processamento.

Não há lookahead nem atraso de bloco. Sample-and-hold retém sinal por até um
período do clock (50 ms em 20 Hz). Envelope e sample-and-hold têm memória;
`prepare()` limpa todo o estado. Entrada ausente continua forçando silêncio
nas saídas do aplicativo. Proteções sanitizam NaN/Inf e contêm em ±32 antes
do volume/clamp final. Serra, dobras e quantização podem gerar aliasing;
não há oversampling neste bloco. CPU e timbres precisam de validação real.

## NAM/A2 e IR

`StereoModelChain` divide a entrada mono após o drive entre dois `ModelChain`
independentes, cada qual com NAM mono, EQ e IR. A UI apresenta NAM L e NAM R
com carga, remoção, estado/taxa e bypass próprios. EQ tonal, IR e controles
pós-gabinete são compartilhados; históricos de todos os estágios são separados.
Carregar IR constrói duas instâncias no worker antes de instalar qualquer uma;
falha preserva as duas IRs anteriores. Com exatamente um NAM carregado, em qualquer slot, o `ModelChain` desse slot
processa uma vez e sua saída após EQ/IR é copiada para L e R. O bypass do
modelo carregado controla os dois lados; o bypass do slot vazio não interfere.
Com dois arquivos carregados, há dois caminhos independentes, mesmo que um
esteja em bypass ou com erro de preparo/taxa. A presença do arquivo define o
roteamento, e não o estado ready. Carga/remoção muda o roteamento com callback
parado e monitoramento desligado, sem alocação ou mudança de propriedade no
processamento. Sem nenhum modelo, ambos os lados passam a entrada com EQ/IR
disponíveis. Bypass de cada NAM suaviza também sua EQ em 20 ms.
A primeira saída recebe L, a segunda R; com uma única saída usa-se `(L+R)/2`
após ganho, clamp e monitoramento. Saídas adicionais são zeradas. O pico de
saída agrega ambos os lados. Não há compensação de fase/latência entre modelos
nem atraso fixo novo pelo roteamento. Dois modelos/IRs e históricos de efeitos
por canal aumentam o custo de CPU/memória, ainda a validar com hardware.

O adaptador usa NAM Core na revisão fixa documentada em
[third_party/README.md](../third_party/README.md). CMake compila somente seu
núcleo, com otimização e sem `fast-math`; não usa o build de ferramentas upstream.

Arquivos são lidos em worker; o callback é removido antes da carga e
reinstalado ao terminar. A UI só troca/destrói modelos com o callback parado.
Carregar/remover um arquivo desliga o monitoramento e exige reativação.
Falhas de carregamento preservam o modelo anterior. Preparar/aquecer modelos
ocorre em `audioDeviceAboutToStart()`, fora do processamento, com subblocos
de até 128 amostras. São exercitados comprimentos de 1 a 128 no preparo.

Modelos NAM cuja taxa seja incompatível com a interface ficam em passagem
direta, com aviso da taxa necessária. A EQ continua disponível. IRs são
reamostradas pelo motor Linear do NAM Core. Erros de preparo deixam o modelo
afetado em passagem direta. Bypasses de NAM/IR suavizam mix em 20 ms, mantendo
o processamento para conservar estado e caudas.

Só se aceitam modelos de uma entrada e uma saída e arquivos até 32 MB.
IRs são WAV mono de até 1 s, 8–192 kHz, sem normalização automática. Pesos,
amostras não finitas e configurações LSTM com pesos truncados são recusados.
Modelos, IRs e configurações ainda não são persistidos.

## Latência e validação

O atraso fixo introduzido pelo drive é 32 amostras (0,67 ms em 48 kHz), sempre
presente inclusive em bypass. A convolução NAM Linear combina taps diretos e
FFT particionada sem atraso adicional de bloco. Modelos NAM e IRs podem conter
seu próprio atraso; não há compensação automática. A latência física total
inclui conversores, entrada/saída, buffers e agendamento. Não foi medida.

Os testes estéreo verificam transferências diferentes em L/R, ausência de
processamento em série, históricos independentes, bypass individual, slot vazio,
silêncio, extremos, taxa incompatível e independência de blocos sem alocação.
Os testes verificam ganhos, resposta de EQ, efeito de todos os knobs/modos de
drive, diferenças entre modelos, silêncio, extremos, transições, independência
de blocos e atraso de bypass. IR direta/FFT é comparada ao impulso esperado em
44,1/48/96 kHz. LSTM, WaveNet e A2 são exercitados offline. Contadores de
new/delete e proibição de malloc do Eigen verificam os caminhos testados.
EQ selecionável verifica resposta de cada banda, trocas de modo e bypass.
Os dez tipos de delay/reverb verificam impulsos, taps, Cor, pré-delay, difusão,
caudas, damping, trocas, bypass, ordem entre os
efeitos e independência de blocos em taxas de 8 a 384 kHz. Contadores de
new/delete verificam também os novos processadores.
Isso não substitui perfil de CPU, comparação musical e validação com hardware
em [audio-validation.md](audio-validation.md).

## Interface e texto

O desenho vetorial JUCE mostra dez blocos compactos na ordem da cadeia:
Drive, Amp interno, NAM L/R, Gabinete, Experimental, Equalizador, FX 1, FX 2, Delay e Reverb. `SignalModuleButton`
fornece seleção por clique/teclado e separa o destaque de edição da luz e texto
Ativo/Bypass. A paleta compartilhada em `InterfaceTheme.h` usa cinza claro, lilás e roxo,
com inspiração no SNES de 16 bits. Superfícies planas, cantos retos, medidores
segmentados e detalhes quadrados reduzem o ruído visual. A marca Retro Board
é desenhada em uma grade de pixels 5 × 7, sem imagens ou fontes externas.
Fundos coloridos e barras superiores identificam as famílias de efeitos, mesmo
com o áudio em bypass; a seleção intensifica a cor e ganha borda escura e o foco por teclado ganha contorno roxo. Títulos auxiliares e
resumos usam fonte monoespaçada; nomes e valores mantêm fontes legíveis.
Resumos mostram pedal/algoritmo escolhido, quantidade de bandas
e roteamento NAM (um em L+R ou dois em L/R).

Apenas os controles do módulo selecionado ficam visíveis no editor abaixo.
As instâncias dos controles permanecem vivas; selecionar não altera os
parâmetros nem prepara, limpa ou troca os processadores. A seleção pertence
somente à UI. Controles de bypass continuam independentes da seleção.
Drive, delay e reverb conservam footswitch fosco no editor. O editor NAM
tem dois slots largos para arquivo/estado/carga/remoção, com EQ compartilhada
ao lado. Equalizador usa a mesma área; configuração de áudio é um painel
sobreposto recolhível. Selecionar um módulo fecha esse painel.

A tipografia usa tamanho intermediário: menus e valores de knobs em 18 pontos,
botões em 16 e nomes dos módulos em 17 pontos. Informações auxiliares usam
3 pontos a mais que a interface inicial; resumos de 14 pontos podem ocupar
duas linhas. A EQ densa usa 12 pontos nos rótulos e 13 nos valores.

A área lógica mede 1120 × 780 pontos. A janela redimensionável aplica uma
transformação uniforme, centralizada no espaço disponível, com tamanho inicial
limitado à área útil da tela. Não há barras de rolagem na pedaleira. A escala
preserva proporções e áreas de interação; janelas menores reduzem também os
textos. O seletor de dispositivos mantém sua rolagem interna independente.
Knobs de drives mudam de nome/função conforme o pedal e preservam os valores
por modelo durante a sessão. Nenhum desenho ocorre no callback de áudio.

Fontes são UTF-8. Literais com acentos/símbolos usam conversão explícita
`juce::String::fromUTF8`, inclusive o helper `utf8` da UI. O construtor de
`String` a partir de `const char*` interpreta ASCII.
