# Roteiro de desenvolvimento

## M0 — Base do projeto (esta entrega)

- [x] Instruções para Codex, arquitetura e builds separados.
- [x] Núcleo DSP independente com ganho, mix, overdrive e bypass suavizado.
- [x] Testes numéricos e workflow de CI para DSP.
- [x] Código inicial do aplicativo JUCE e seleção de dispositivos.
- [x] Compilar a aplicação no Mac com JUCE instalado (Debug, Apple Silicon).
- [ ] Concluir protocolo de entrada/saída com interface real.
  Teste inicial com guitarra aprovado pelo usuário em 30/11/2026; sem registro
  de interface, taxa/buffer, duração, reconexão ou medição de latência.

Critério: testes verdes, aplicativo aberto e instrumento audível na interface.
O código da base não representa validação de hardware concluída.

## M1 — Caminho de áudio confiável

- Suavizar liga/desliga do monitoramento e trocas de entrada.
- Exibir dispositivo ativo, erros de áudio, sample rate, buffer e latência reportada.
- Medidores de entrada/saída e indicação de clipping por atômicos.
- Persistir dispositivo e configuração fora do callback.
- Tratar desconexão/reconexão e falta de permissão com mensagens claras.

Critério: tocar por 30 minutos sem falhas; testar reinício e reconexão;
registrar hardware, versão do macOS e resultados.

## M2 — Primeira pedaleira musical

Antecipação implementada: banco de dez estudos de drives com oversampling 4×,
controles específicos e transições suaves; EQ de três bandas no amplificador.
Também implementados EQ independente de 3/7/15/31 bandas e delay → reverb
pós-gabinete, com bypasses próprios e buffers preparados fora do callback.
Há testes offline de resposta, repetições, caudas e continuidade. A fidelidade dos drives ainda
precisa de referências medidas; hardware, CPU e comparação musical pendentes.


- Separar unidades de efeito e criar bypass por unidade.
- [x] Noise gate com envelope, histerese de 6 dB e ataque/hold/release; bypass independente.
- [x] Delay com buffer pré-alocado, limites de feedback e transições suaves.
- [x] Reverb algorítmico mono após o delay, com decaimento e abafamento.
- [x] Delays Digital/Analógico/Multi-tap/Fita/Rítmico e reverbs Room/Hall/Plate/Chamber/Cathedral selecionáveis,
  com controles, ajustes por tipo durante a sessão e transições de 20 ms.
- [x] Bloco Experimental com Synth/Ring Mod/Bitcrusher/Wavefolder,
  substituição suave de NAM/EQ tonal/IR e restauração dos bypasses anteriores.
- [x] Dois slots FX pós-EQ: Chorus/Ensemble/Deep, Flanger, Phaser, Tremolo, Vibrato, Auto-wah
  e Boost de 0 a +18 dB, com bypass e ajustes por tipo independentes.
- [x] EQ selecionável pós-gabinete: modos de 3, 7, 15 e 31 bandas.
- Comparar som e níveis com sinais de referência e gravações reais.

Critério: testes de estabilidade, continuidade, clipping e custo de CPU em cada
efeito; nenhuma alocação durante processamento.

## M3 — Amplificador e gabinete

Antecipação implementada: blocos NAM/A2 e IR mono, com carregamento de arquivos,
bypass suavizado e testes offline de modelos/convolução. A integração usa NAM
Core. Também implementados dois NAM em paralelo (L/R) com bypass e carga
independentes, entrada mono compartilhada e processamento pós-NAM separado
por canal; um único modelo em qualquer slot alimenta automaticamente L+R.
Interface com dez blocos compactos selecionáveis e editor de parâmetros
compartilhado; NAM com slots lado a lado e EQ ao lado. Testes offline verificam
separação, continuidade, bypass único e transição entre um e dois modelos. Faltam validação com hardware, perfil de CPU e comparações musicais.
O M0 ainda aguarda sua validação real; esta antecipação não encerra os marcos.


- [x] Banco interno de onze estudos de amps, incluindo Dumble ODS #124, com pesquisa de esquemas.
- [x] Seis cabs algorítmicos selecionáveis em alternativa à IR carregada.
- Calibrar modelos, níveis e resposta contra referências medidas.
- Convolução de IR com carregamento/preparo fora do callback.
- Analisar latência, consumo de CPU e compensação de ganho.

Critério: comparação de resposta com referência offline e estabilidade com IRs
válidas, inválidas e de durações diferentes.

## M4 — Uso diário

- Presets versionados e restauração de sessão.
- [x] Controle MIDI por CC/notas, aprendizado, canal e modos momentâneo/latched.
- [x] Afinador cromático para guitarra/baixo, A4 ajustável e mute suavizado.
- UI de pedais e reordenação segura da cadeia.
- Build Release, assinatura, notarização e decisão de licenciamento.
- AU/VST3 somente se o produto passar a exigir uso dentro de DAW.

Critério: critérios de aceite próprios por funcionalidade e teste completo do
fluxo de tocar, salvar, fechar e reabrir.
