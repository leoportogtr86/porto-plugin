# Retro Board

Base para desenvolver com o Codex uma **pedaleira standalone para macOS**,
conectando guitarra ou baixo a uma interface de áudio e processando o som em
tempo real com DSP programado em C++20.

## Estado atual

- Cadeia standalone: ganho de entrada → noise gate → drive selecionável → Amp interno ou NAM L/R em paralelo → EQ
  de três bandas → IR por canal → Experimental (alternativa a NAM/gabinete) → EQ selecionável → FX 1 → FX 2 → delay → reverb → ganho de saída → contenção de amplitude em ±1.
- Dez estudos de drives com controles específicos e oversampling 4×: TS9, OCD,
  Klon, Bluesbreaker, SD-1, DS-1, RAT, Timmy V2, Big Muff e BD-2.
- EQ independente de 3, 7, 15 ou 31 bandas; cinco delays e cinco reverbs mono,
  selecionáveis e com bypass próprio: Digital/Analógico/Multi-tap/Fita/Rítmico e
  Room/Hall/Plate/Chamber/Cathedral. FX 1 e FX 2 incluem Chorus, Ensemble e Deep.
- Suavização de parâmetros com constante de tempo de 20 ms.
- Testes sem hardware e configuração CMake reproduzível.
- Interface inspirada no SNES de 16 bits, em cinza e lilás, com marca pixelada, módulos de sinal, EQ selecionável, knobs,
  medidores reais e configuração de áudio recolhível.
- Carregamento de modelos NAM/A2 e IR WAV mono, com bypass independente e
  carregamento em segundo plano com o callback interrompido.
- Aplicação JUCE: seleção de dispositivos, sample rate e
  buffer; escolha da entrada ativa; saída estéreo L/R e monitoramento desligado
  ao iniciar.
- Instruções para o Codex em [AGENTS.md](AGENTS.md).

Aplicação compilada em Debug para Apple Silicon (arm64), com testes do DSP
aprovados. O usuário relatou teste bem-sucedido com guitarra em 30/11/2026, antes dos novos FX.
O protocolo completo de hardware continua pendente.
NAM e IR têm validação offline; hardware, taxa e buffer da sessão não foram registrados.
Gate, afinador cromático e controle MIDI estão disponíveis; presets persistentes ainda são futuros.
Os drives são aproximações de topologia ainda não calibradas com hardware;
o oversampling 4× reduz aliasing. Atraso DSP do drive: 32 amostras, inclusive
em bypass. O núcleo legado `Pedalboard` mantém seu protótipo `tanh` para testes
e compatibilidade; o aplicativo usa `DriveBank`.

## Estrutura

```text
AGENTS.md                 orientação do Codex e regras de tempo real
CMakeLists.txt            biblioteca DSP, testes e aplicação opcional
CMakePresets.json         builds separados para DSP e macOS
apps/standalone/          aplicação JUCE e integração de áudio
src/dsp/                  processamento C++20 independente
tests/                    testes do DSP
docs/
  architecture.md         fluxo de sinal e responsabilidades
  roadmap.md              marcos e critérios de aceite
  audio-validation.md     teste com interface de áudio real
  codex-workflow.md        exemplos de tarefas para o Codex
  decisions/0001-stack.md decisão inicial de tecnologia
third_party/              instruções para obter o JUCE
.github/workflows/        verificação automatizada do DSP
```

## Preparar o Mac

Instale o Xcode Command Line Tools e CMake 3.22 ou superior. Se já usa Homebrew:

```sh
xcode-select --install
brew install cmake
```

### Compilar e testar somente o DSP

Não precisa do JUCE nem de interface de áudio:

```sh
cmake --preset dsp-debug
cmake --build --preset dsp-debug
ctest --preset dsp-debug
```

### Compilar o aplicativo standalone

Com JUCE e NAM Core disponíveis conforme [third_party/README.md](third_party/README.md),
compile e abra com:

```sh
./run.sh
```

O script configura o preset `macos-debug`, compila o alvo `PortoPedalboard` e
abre o aplicativo somente se o build terminar com sucesso. Pode ser chamado
de qualquer pasta pelo caminho completo. Use `JOBS=2 ./run.sh` para limitar o
paralelismo; o padrão é 4. Os testes continuam sendo executados separadamente.

Para obter a dependência e executar os comandos manualmente, siga
[third_party/README.md](third_party/README.md):

```sh
# Obtenha JUCE e NAM Core conforme third_party/README.md.
cmake --preset macos-debug
cmake --build --preset macos-debug --parallel 4
ctest --preset macos-debug
open "build/macos-debug/apps/standalone/PortoPedalboard_artefacts/Debug/Retro Board.app"
```

Uma cópia existente do JUCE pode ser usada com
`cmake --preset macos-debug -DPORTO_JUCE_PATH=/caminho/para/JUCE`.
A configuração do projeto não baixa dependências automaticamente.
O build com Makefiles/Ninja assina o pacote localmente com assinatura ad hoc;
assinatura Developer ID e notarização para distribuição são etapas futuras.

## Tocar com a interface

1. Conecte o instrumento à entrada Hi-Z da placa e fones/monitores à saída dela.
2. Abra **Configurar áudio**, escolha a interface de entrada e saída e ajuste os canais.
3. Comece com 48 kHz e buffer de 128 ou 256 amostras, conforme o hardware.
4. Clique em **Iniciar áudio** e conceda a permissão de entrada de áudio do macOS.
5. Escolha **Entrada ativa 1** ou **2**, conforme os canais habilitados no seletor.
6. Ative **Ouvir instrumento**, ajuste os ganhos e teste o overdrive.

No topo, **Gate**, **Afinador** e **MIDI** abrem seus editores:

- **Gate**: limiar −90 a −10 dBFS, ataque 0,5–20 ms, hold 0–200 ms e release
  10–500 ms. Fica após o ganho de entrada e antes do drive; histerese de 6 dB.
  Inicia em bypass e deixa as caudas de delay/reverb continuarem.
- **Afinador**: ative **Afinador ativo**, inicie a captura de áudio e toque uma
  corda por vez. Mostra nota/oitava, Hz e cents, para 30–1200 Hz. A4 ajustável
  de 430 a 450 Hz. **Silenciar ao afinar** vem marcado: ao ativar o afinador,
  a saída silencia suavemente, preservando o estado de Ouvir instrumento.
  A análise usa a entrada limpa, antes do ganho/gate, e funciona com o
  monitoramento desligado. Sem captura/sinal periódico, mostra um traço.
- **MIDI**: selecione uma entrada e canal (padrão: todos), depois o modo do
  footswitch. **Alternar por pressão** serve para CC momentâneo (127 ao
  pressionar, 0 ao soltar); **Seguir valor CC** atende controles latched.
  O mapa inicial é CC20 Gate, 21 Drive, 22/23 FX, 24 Delay, 25 Reverb,
  26 Experimental, 27 Afinador, 28 Amp interno, 29 Gabinete e CC7 Volume.
  Escolha o destino, clique **Aprender** e mova um CC ou pressione uma nota.
  Volume aceita somente CC e vai de −60 a 0 dB. Notas alternam na pressão.
  Uma atribuição conflitante é removida do destino anterior; **Restaurar mapa**
  recupera os CCs padrão. Conexões e mapas não persistem nesta versão.

**Amp interno** oferece onze estudos de amplificadores: Fender Champ, Deluxe,
Bassman, Twin Reverb e Princeton; Marshall JTM45, Plexi e JCM800; Vox AC15 e
AC30; Dumble ODS #124. Escolha o modelo e ative seu footswitch para substituir
os NAM, sem precisar de arquivos. Gain, Graves, Médios, Agudos, Presença e
Master são compartilhados entre os modelos. Ao desligar, retornam os NAM e
seus bypasses anteriores. O bloco começa desligado.

Em **Gabinete**, escolha **IR WAV carregada** ou um dos seis cabs internos:
1×8 Tweed, 1×12 Americano, 2×12 Aberto, 4×10 Tweed, 2×12 Britânico e
4×12 Britânico. Ative o bloco e ajuste Brilho/Nível nos perfis internos.
A IR anterior é preservada. As opções internas são filtros algorítmicos;
os amps são aproximações de topologias, sem calibração com hardware.
[Esquemas consultados, modelos e limites](docs/amp-models.md).

No bloco **Drive**, escolha o pedal no seletor. Os knobs mudam para os
controles do modelo e mostram posição de 0 a 10; duplo clique restaura 5.
O OCD tem LP/HP e o Timmy V2 tem três modos de clipping. RAT Filter e Timmy
Bass/Treble cortam frequências ao girar para a direita. Referências, circuitos,
faixas e limites estão em [docs/drive-models.md](docs/drive-models.md).

No editor **NAM L / R**, Graves/Médios/Agudos variam de −12 a +12 dB, com duplo
clique para 0 dB. A EQ fica depois do NAM e antes da IR, funciona sem modelo
carregado e é desativada em cada lado junto com o respectivo NAM pelo botão de bypass L ou R. Os três ajustes de EQ são compartilhados.

Prefira a mesma interface para entrada e saída. Desative o direct monitoring
da placa para avaliar apenas o sinal processado. Comece com o volume físico
baixo; se houver realimentação, desative **Ouvir instrumento**. A contenção
digital em ±1 não substitui um limiter nem controla o volume da interface.

Selecione **Equalizador** na cadeia ou no topo para escolher 3, 7, 15 ou 31 bandas, ajustar cada
banda de −12 a +12 dB e ativar o módulo. **Zerar bandas** restaura apenas o modo
selecionado; duplo clique zera uma banda. Os valores de cada modo permanecem
na sessão, sem persistência em disco. Este EQ fica após o gabinete e antes
dos efeitos de ambiência; é independente da EQ do amplificador.

A cadeia mostra dez blocos compactos: **Drive**, **Amp interno**, **NAM L / R**, **Gabinete**,
**Experimental**, **Equalizador**, **FX 1**, **FX 2**, **Delay** e **Reverb**. Clique em um bloco para abrir seus
parâmetros no editor abaixo. A borda destaca a seleção; a luz e o texto
Ativo/Bypass mostram o estado do áudio. Selecionar um bloco preserva o som e
os ajustes dos demais efeitos. O footswitch no editor alterna o bypass.

O editor NAM mostra L e R lado a lado, com nomes de arquivo, estados, botões
de carga/remoção e EQ compartilhada. Um modelo alimenta L+R; dois modelos
ocupam seus respectivos lados. O resumo na cadeia indica esse roteamento.
Delay e reverb mostram seletores de tipo e knobs maiores no editor:

| Tipo | Característica | Controles |
| --- | --- | --- |
| Delay Digital | Repetições limpas | Tempo (20–2000 ms), Feedback (0–0,85), Mix (0–1) |
| Delay Analógico | Perda de agudos e saturação suave nas repetições | Os mesmos + Cor (0–1, escuro → brilhante) |
| Delay Multi-tap | Três repetições em 1/3, 2/3 e no tempo completo | Os mesmos + Taps (0–1, nível das duas repetições intermediárias) |
| Reverb Room | Reflexões compactas | Decaimento nominal (0,2–10 s), Abafamento (0–1), Mix (0–1), Pré-delay (0–200 ms), Difusão (0–1) |
| Reverb Hall | Reflexões mais espaçadas, três difusores | Os mesmos, com padrão de cauda mais longa e pré-delay de 25 ms |
| Reverb Plate | Ataque mais rápido, quatro difusores | Os mesmos, com padrão mais brilhante e difuso |

Os ajustes de cada tipo são preservados durante a sessão, sem gravação em disco.
A troca faz uma transição de 20 ms entre vozes preparadas; uma voz recém-escolhida
precisa receber sinal para formar sua cauda. Room/Hall/Plate são aproximações
algorítmicas de caráter, sem simulação física ou IR. No Multi-tap, Tempo define
o último tap; Feedback recircula esse tap e Taps normaliza a soma das repetições.
Cor usa corte de aproximadamente 400 Hz a 10 kHz, limitado pela taxa de áudio.
Mais Abafamento absorve mais agudos; Difusão altera a distribuição das reflexões.
O decaimento é um T60 nominal nas baixas frequências.
Mix acrescenta o efeito mantendo o sinal direto; volumes altos podem atingir
a contenção final. Delay e reverb iniciam em bypass. Seus
**footswitches**, com indicador e indicação **Ativo/Bypass**, suavizam a transição.
O bypass silencia as caudas. Alterar o tempo do delay pode variar a afinação das
repetições. A janela é redimensionável e ajusta a escala da pedaleira inteira à área
disponível, sem rolagem horizontal ou vertical.

Os blocos **FX 1** e **FX 2** ficam em série após o EQ, antes do delay/reverb.
Cada um oferece Chorus, Flanger, Phaser, Tremolo, Vibrato, Auto-wah e Boost,
com seletor, ajustes por tipo durante a sessão e footswitch independente.
Ambos iniciam em bypass. Velocidade vai de 0,1 a 10 Hz; Profundidade e Mix,
de 0 a 1. Flanger também tem Feedback de 0 a 0,85. Mix faz mistura seco/efeito;
Vibrato com Mix 1 remove o sinal seco. Auto-wah reage ao envelope e ao LFO;
Profundidade aumenta também a sensibilidade ao ataque.
Boost mostra somente Ganho, de 0 a +18 dB (padrão +6 dB), aplicado após o
amplificador/gabinete. Dois boosts somam ganho e podem atingir o clamp final;
acompanhe o medidor de saída. São efeitos algorítmicos, sem emulação de marcas.

O bloco **Experimental** substitui o caminho Amp interno ou NAM + EQ do amplificador + gabinete
quando ativado. Os arquivos e bypasses anteriores são preservados e voltam ao
desligá-lo, com transição de 20 ms. Os resumos de NAM/Gabinete indicam
**Bypass / EXP**, e seus botões de ativação ficam indisponíveis enquanto ele
está ativo. EQ pós-gabinete, FX 1/FX 2, delay/reverb e volume continuam disponíveis.

- **Synth**: oscilador seno/serra com envelope de amplitude da guitarra. A
  frequência é fixa e ajustável, sem rastreamento da nota tocada.
- **Ring Mod**: multiplicação do instrumento pela portadora senoidal.
- **Bitcrusher**: sample-and-hold com redução de resolução de 12 até 2 bits.
- **Wavefolder**: dobras senoidais com modulação da portadora.

Frequência: 20–2000 Hz; Caráter: 0–1 (forma/drive/resolução/dobras conforme o
tipo); Mix: 0–1; Nível: 0–1, padrão 0,5. O módulo inicia em bypass, com Synth
em 220 Hz. Os quatro algoritmos compartilham ajustes durante a sessão.
São timbres experimentais: serra, quantização e dobras produzem aliasing
intencional, sem oversampling. O envelope tem ataque de 5 ms e retorno de
100 ms; Synth e Wavefolder podem soar brevemente após parar a corda.

Para carregar amplificador e gabinete:

- **NAM L / R → Carregar NAM L / Carregar NAM R**: escolha dois modelos NAM, incluindo A2, um para cada lado. Ambos recebem a mesma entrada mono após o drive; L vai à primeira saída e R à segunda. Com apenas um modelo carregado, em L ou R, ele alimenta automaticamente as duas saídas. Ao carregar o segundo, cada modelo ocupa seu lado. Com uma única saída, o app usa a média de L e R.
  Cada modelo precisa ser mono. Se a taxa de treinamento diferir da interface e
  o modelo não tiver adaptação de taxa, o bloco fica em passagem direta e
  mostra um aviso; ajuste a taxa em **Configurar áudio**.
- **Gabinete → Carregar .wav**: escolha uma IR WAV mono, até 1 segundo,
  entre 8 e 192 kHz. A IR é reamostrada para a taxa da interface, sem
  normalização automática. WAV estéreo é recusado nesta etapa.
- **Ativo/Bypass** alterna cada bloco (com um modelo, NAM e EQ nas duas saídas; com dois, apenas no respectivo lado); **Remover** descarrega seu arquivo.
  Sem nenhum modelo NAM ou sem IR, o respectivo estágio passa o sinal diretamente; a EQ pode continuar ativa. Carregar ou remover um arquivo
  desliga o monitoramento: reative **Ouvir instrumento** depois.

Arquivos têm limite de 32 MB. Os modelos e a configuração não são persistidos.
O medidor de entrada mostra o sinal capturado antes do ganho; o de saída mostra
as amostras enviadas à interface. A EQ usa três filtros reais, independentes do modelo NAM escolhido.

O footswitch fosco no editor **Drive** alterna o bypass: a luz roxa e o
texto indicam o estado do efeito. O bypass do pedal desliga apenas o drive; NAM, EQs, IR, delay, reverb e ganhos continuam ativos.
Os knobs aceitam arraste, edição do valor e duplo clique para restaurar o padrão. O sinal permanece separado em L/R após os NAM: gabinete, EQ, delay e reverb
têm estados próprios por canal e controles compartilhados. A mesma IR mono é
aplicada aos dois lados, sem somá-los. Modelos diferentes podem criar imagem
estéreo; modelos idênticos com ajustes iguais produzem dual mono. Não há
compensação de fase ou atraso entre os modelos. Saídas além de L/R recebem silêncio.

## Trabalhar com o Codex

Abra esta pasta no Codex e peça uma tarefa com comportamento e critério de
aceite. Exemplos e ordem sugerida em [docs/codex-workflow.md](docs/codex-workflow.md).
Consulte [o roteiro](docs/roadmap.md) para continuar a implementação.

## Referências

- [Neural DSP: referência de organização visual](https://neuraldsp.com/plugins/archetype-tim-henson)
- [NAM Core: motor de modelos e convolução](https://github.com/sdatkinson/NeuralAmpModelerCore)
- [JUCE: configuração com CMake](https://github.com/juce-framework/JUCE/blob/8.0.17-security/docs/CMake%20API.md)
- [JUCE: contrato do callback de áudio](https://docs.juce.com/master/classjuce_1_1AudioIODeviceCallback.html)
- [Versão de referência do JUCE](https://github.com/juce-framework/JUCE/releases/tag/8.0.17-security)

A licença do projeto ainda deve ser escolhida pelo autor. Antes de distribuir,
revise os termos presentes no checkout do JUCE e nas futuras dependências.
