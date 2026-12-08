# Banco de drives

O bloco Drive oferece dez estudos DSP de topologias de pedais, com controles
correspondentes aos circuitos de referência. O seletor preserva posições e
modos por modelo durante a sessão. Todos os controles atuam no áudio; não
são somente elementos gráficos. O bypass do footswitch afeta só este bloco.

## Referências e controles

Os esquemas foram consultados em 28/11/2026. PDFs Aion são projetos de
reconstrução e podem incluir modificações que não existem no pedal original.
O Porto usa as funções externas indicadas abaixo, sem importar seus extras
DIY como Sweep, Bass Trim ou switches de diodos que não pertencem à versão
escolhida. Nomes comerciais são referências comparativas; não há afiliação
com os fabricantes nem uso de seus logotipos.

| Seleção | Controles disponíveis | Topologia incorporada | Esquema consultado |
| --- | --- | --- | --- |
| TS9 | Drive, Tone, Level | Clipping simétrico no feedback; caminho de graves preservado, rede 4,7 kΩ / 47 nF e ganho de 51 kΩ + potenciômetro de 500 kΩ | [Aion Stratus, p. 6](https://aionfx.com/app/files/docs/stratus_documentation.pdf) |
| OCD | Drive, Tone, Volume; LP/HP | Ganho dependente de frequência, clipping shunt com joelho mais alto e assimétrico; HP aumenta presença/nível | [Aion Titan, p. 8](https://aionfx.com/app/files/docs/titan_documentation.pdf) |
| Klon | Gain, Treble, Output | Gain vincula ganho e blend limpo/saturado; clipping de joelho baixo e controle de agudos após a soma | [Aion Refractor, esquema e descrição do potenciômetro duplo](https://aionfx.com/app/files/docs/refractor_documentation.pdf) |
| Bluesbreaker | Gain, Tone, Volume | Ganho em dois estágios e clipping de feedback com diodos em série; filtro passivo de agudos | [Aion Cerulean, p. 6](https://aionfx.com/app/files/docs/cerulean_documentation.pdf) |
| SD-1 | Drive, Tone, Level | Clipping assimétrico 1:2 no feedback, ganho de 33 kΩ + 1 MΩ sobre 4,7 kΩ | [BOSS Service Notes, p. 2](https://www.synfo.nl/servicemanuals/Boss/BOSS_SD-1_SERVICE_NOTES.pdf) |
| DS-1 | Dist, Tone, Level | Pré-estágio não linear, ganho de op-amp, clipping shunt e mistura de ramos graves/agudos com cavidade nos médios | [Aion Comet, p. 8](https://aionfx.com/app/files/docs/comet_documentation.pdf) |
| RAT | Distortion, Filter, Volume | Dois ramos de ganho RC, saturação de alimentação/slew simplificado, diodos shunt e filtro passa-baixas | [Aion Helios, p. 7](https://aionfx.com/app/files/docs/helios_documentation.pdf) |
| Timmy V2 | Gain, Bass, Treble, Volume; Simétrico/Assimétrico/Headroom | Corte de graves antes dos diodos, corte de agudos depois; três configurações de diodos | [Aion Termina, p. 6 e notas de versões](https://aionfx.com/app/files/docs/termina_documentation.pdf) |
| Big Muff | Sustain, Tone, Volume | Dois estágios de clipping com filtragem entre eles; tone por mistura passiva de graves/agudos, inspirado no Ram's Head | [Aion Halo, p. 7](https://aionfx.com/app/files/docs/halo_documentation.pdf) |
| BD-2 | Gain, Tone, Level | Duas etapas não lineares de ganhos vinculados, filtragem entre estágios e reforço de graves na saída | [Aion Sapphire, p. 9](https://aionfx.com/app/files/docs/sapphire_documentation.pdf) |

## Sentido e unidades

Os knobs mostram posição de **0 a 10**, não dB ou valores medidos de
resistência. O DSP recebe valores normalizados de 0 a 1. O duplo clique volta
a 5. Level/Volume/Output controla a saída do pedal, antes de NAM e IR; o ganho
global de saída permanece depois da cadeia inteira.

- RAT: Filter para a direita **corta mais agudos**.
- Timmy V2: Bass e Treble para a direita **cortam** suas respectivas faixas,
  preservando o sentido do V2; o projeto Termina inverte esse sentido no PCB.
- Klon: Gain aumenta a saturação e reduz simultaneamente a parcela limpa.
- OCD: HP aumenta presença/nível; LP mantém a resposta mais contida.
- Timmy: os modos mudam a simetria e o número equivalente de diodos em série.

## Implementação e limites

`src/dsp/DriveBank` usa redes RC reduzidas, ganhos vinculados e solução
numérica limitada da equação não linear de diodos. Os modelos têm caminhos
de sinal diferentes: não são dez nomes para o mesmo `tanh`. Ainda são
**aproximações de topologia**, não simulação completa de todos os componentes
nem réplicas calibradas. Curvas de potenciômetros, curvas de diodos, estágios
de transistores, tone stacks ativos/passivos e alimentação foram simplificados.
As variações históricas de cada produto não são todas reproduzidas.

Há oversampling 4× com FIR de 129 taps na interpolação e decimação. Os FIRs
somam **32 amostras de atraso** na taxa da interface (0,67 ms em 48 kHz),
inclusive em bypass, cujo caminho seco é compensado. Isso não é uma medição
de latência física de ida e volta. Não elimina todo aliasing.

Tabelas de ganhos/filtros e buffers fixos são preparados em `prepare()`.
Knobs são suavizados por amostra com constante de tempo de 20 ms; troca de
modelo/modo usa crossfade linear de 20 ms entre duas vozes pré-alocadas.
Escolhas rápidas aguardam a transição atual e passam à seleção mais recente.
Nada é carregado, alocado ou destruído no callback. O processamento continua
em bypass para conservar o histórico dos filtros.

A validação offline verifica silêncio, limites, efeito de cada controle/modo,
respostas distintas, sentido do RAT e Timmy, continuidade entre blocos,
transições e atraso de bypass. Ainda faltam gravações/medições de referência
para avaliar fidelidade sonora, além do teste de CPU e áudio com hardware real.
