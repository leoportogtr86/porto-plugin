# Validação de áudio real

Preencha um registro por sessão. Testes offline não validam hardware ou som.

```text
Data / revisão do código:
Mac / arquitetura / versão do macOS:
Interface / driver / firmware:
Entrada Hi-Z / canais ativos / saídas:
Sample rate / buffer:
Build / versão do JUCE:
Resultado / falhas / evidências:
```

## Procedimento

1. Inicie com fones e volume físico baixo, monitoramento do app desligado e
   direct monitoring da interface desativado.
2. Escolha entrada e saída da mesma interface; confirme sample rate e buffer.
3. Autorize a captura de áudio no macOS e inicie o callback.
4. Ative o monitoramento; confirme a entrada escolhida e áudio nas duas saídas.
5. Teste entrada desconectada, canal inexistente, silêncio e sinal forte.
6. Selecione todos os blocos na cadeia: apenas o editor deve mudar; notas e
   caudas devem continuar, com os mesmos valores e estados de bypass ao voltar.
   Confira resumo/LED de cada bloco e operação dos footswitches no editor.
   Varie entrada/controles do pedal/EQ/saída/bypass; registre estalos, clipping ou aliasing.
   Percorra os dez drives, seus knobs e modos, incluindo volume mínimo,
   RAT Filter e cortes do Timmy no sentido correto. Teste trocas rápidas de
   modelo/modo e bypass sustentando notas. Varie os três controles de EQ com
   e sem NAM, confirme neutralidade em 0 dB e bypass conjunto NAM/EQ.
   Carregue NAM/A2 e IR WAV mono: confirme a troca com monitoramento desligado,
   depois reative-o e compare cada bloco ativo/em bypass. Confirme os avisos de
   taxa incompatível do NAM, WAV estéreo, arquivos inválidos e IR acima de 1 s.
   Teste modelos pequenos e grandes, IR curta/longa e carga/remoção repetidas.
   Carregue modelos diferentes em NAM L e NAM R: isole cada saída física e
   confirme L na primeira e R na segunda, inclusive com IR, EQ, delay e reverb
   ativos. Teste bypass e remoção individual, slot vazio e falha de carga em
   cada lado; o outro modelo deve permanecer. Com apenas um NAM carregado
   (teste tanto L quanto R), confirme o mesmo modelo nas duas saídas e bypass
   conjunto pelo controle desse modelo. Carregue o segundo para confirmar
   separação L/R e remova-o para confirmar retorno automático a L+R. O slot
   vazio deve indicar que usa o outro modelo e ter bypass indisponível. Confira avisos de taxa por lado,
   ambos os modelos iguais (dual mono) e somente uma saída habilitada (média
   L/R). Compare CPU com os dois NAM e duas convoluções em uso. Não marque
   este procedimento como realizado apenas com base nos testes offline.
   Meça CPU e interrupções; confirme silêncio sem entrada, inclusive com NAM
   que produz bias ou ruído. O teste offline não mede capacidade de tempo real.
   Ative EQ selecionável, delay e reverb separadamente e juntos. Confirme a
   ordem gabinete → EQ → FX 1 → FX 2 → delay → reverb.
   Ative Experimental com dois NAM/IR ativos: confirme que deixam de participar do sinal
   audível, que seus controles de ativação ficam desabilitados e que ao
   desligar retornam os estados anteriores (inclusive um lado já em bypass).
   Percorra Synth/Ring Mod/Bitcrusher/Wavefolder e todos os controles; compare
   frequência fixa do Synth com a intensidade da guitarra. Teste silêncio,
   entrada ausente, trocas rápidas e retorno ao caminho NAM/IR com notas/caudas.
   Em cada FX, percorra Chorus/Chorus Ensemble/Chorus Deep/Flanger/Phaser/Tremolo/Vibrato/Auto-wah/Boost,
   varie todos os controles e troque tipos/bypass com notas sustentadas.
   Confirme ajustes independentes por slot/tipo e preservação L/R.
   No Boost, compare 0/+6/+18 dB, depois dois boosts em série, ajustando
   o ganho de saída para observar clipping. Registre CPU com ambos ativos. Percorra 3/7/15/31 bandas, ajuste
   extremos, zere bandas e confira preservação dos valores ao voltar ao modo.
   Confirme bypass independente da EQ do amplificador. No delay, verifique
   repetições em 20/350/2000 ms, feedback máximo, alterações de tempo com nota
   sustentada e transições de bypass. No reverb, compare decaimento curto/longo
   e abafamento mínimo/máximo. Percorra Digital/Analógico/Multi-tap/Fita/Rítmico e
   Room/Hall/Plate/Chamber/Cathedral com notas sustentadas, incluindo trocas rápidas e bypass.
   Confira flutter e Cor no Fita, tap em 3/4 no Rítmico, Cor no Analógico, Taps em 1/3 e 2/3 do tempo no Multi-tap, pré-delay
   e difusão em cada reverb. Ajuste cada tipo, troque e volte para confirmar
   os valores na sessão. Compare níveis e registre CPU das dez vozes.
   Confirme que bypass silencia as caudas e que
   reiniciar/trocar dispositivo limpa os históricos. Confira silêncio sem
   entrada e monitoração desligada mesmo com caudas. Registre clipping,
   estalos, consumo de CPU e interrupções com os três módulos ativos.
   Novos recursos de uso diário e fontes internas:
   - Gate: teste limiar, ataques rápidos, sustain longo, hold/release extremos e
     histerese em sinal fraco; delay/reverb devem continuar após fechar a entrada.
   - Afinador: teste E2/A2 e B0/E1 do baixo, cordas agudas, referência A4 440/442,
     entrada trocada, silêncio e acordes. Compare cents com afinador de referência.
     Confirme leitura com Ouvir instrumento desligado e mute de todas as saídas,
     incluindo caudas; ao sair, o estado anterior de monitoramento deve voltar.
   - MIDI físico: escolha dispositivo/canal e teste CC20–29/CC7, momentâneo,
     latched, NoteOn/Off e velocity zero. Faça aprendizado, atribuição conflitante,
     cancelamento e reset; confirme LEDs/controles/som coerentes. Teste rajadas,
     desconexão/reconexão e abertura/fechamento do app, incluindo afinador/mute.
   - Amp interno: percorra os onze modelos, todos os knobs e níveis; confirme
     que funciona sem NAM e substitui os dois NAM preservando os arquivos.
     Voltar ao modo NAM deve restaurar ambos os bypasses e suas EQs. Teste um e
     dois NAM carregados e compare L/R. Experimental deve substituir todas as fontes.
   - Gabinete: percorra os seis perfis, Brilho/Nível, bypass e volta à IR; confirme
     preservação da IR, ausência de aplicação em série e históricos L/R separados.
     Compare níveis/CPU usando amp e cab internos com e sem NAM/IR carregados.
     Registre diferenças de nível/fase, estalos, clipping e aliasing nas trocas.
7. Teste 44,1/48/96 kHz e buffers suportados de 64/128/256 amostras.
8. Toque por 30 minutos; registre interrupções e uso de CPU do processo.
9. Desconecte/reconecte a interface, altere o dispositivo e feche/reabra o app.
10. Confira a reação à permissão de microfone negada.

## Medir latência

Use uma captura de loopback com impulso conhecido e ligação física de saída
para entrada apropriada. Evite realimentar o caminho monitorado. Meça o
deslocamento em amostras e converta por `1000 × amostras / sampleRate` para ms.
Documente a ferramenta e a topologia. Não trate o tamanho do buffer como
latência total, nem confunda a medição física com a latência informada pelo driver.

## Limitações esperadas da base

- Drives com oversampling 4× ainda podem apresentar aliasing; não foram
  calibrados contra pedais físicos. O drive acrescenta 32 amostras de atraso.
- Seleção de entrada ainda sem crossfade pode gerar clique.
- Carga/remoção de modelos interrompe o áudio e exige reativar o monitoramento.
- Modelos e IRs não são persistidos; IR estéreo ainda não é aceita.
- Dispositivo/configuração ainda não são persistidos.
- Recuperação de erros e desconexões ainda precisa ser aprimorada no M1.

## Relato inicial — 30/11/2026

O usuário informou que tocou com guitarra e que o que havia até então funcionou.
O relato antecede os blocos FX 1/FX 2, Boost e Experimental. Não foram informados interface,
macOS, taxa, buffer, duração ou medições. Isso registra o teste inicial positivo;
os passos completos acima e a validação dos novos FX continuam pendentes.
