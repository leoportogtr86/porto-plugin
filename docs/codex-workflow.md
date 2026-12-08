# Trabalho com o Codex

Abra o repositório como pasta de trabalho. O `AGENTS.md` da raiz define as regras
para qualquer alteração. Não é necessário criar uma skill nem configurar uma
chave de API dentro deste projeto.

## Primeiro ciclo

```text
Leia AGENTS.md e a documentação. Compile e teste o DSP. Depois compile o
standalone com a cópia local do JUCE. Corrija falhas e informe o que ainda
precisa de validação com a interface de áudio real.
```

## Adicionar um efeito

```text
Implemente um noise gate no núcleo DSP, antes do overdrive. Use envelope com
attack/release e histerese. Prepare todo estado fora do callback. Exponha os
parâmetros na aplicação por atômicos lock-free e escreva testes de abertura,
fechamento, silêncio e independência do tamanho de bloco. Atualize os docs.
```

## Depurar o caminho de áudio

```text
O instrumento está na entrada 2 da interface, mas não ouço a saída. Inspecione
a seleção dos canais e o preenchimento das saídas. Faça a menor correção que
resolva o problema e descreva como validar com o hardware.
```

## Revisar tempo real

```text
Revise o callback e todo código chamado por ele. Procure alocações, locks,
acesso a arquivos, logs, parâmetros com data race e mudanças abruptas de ganho.
Indique arquivo/linha, impacto e correção para cada problema encontrado.
```

## Forma de cada tarefa

Defina o comportamento desejado, parâmetros/unidades e um critério verificável.
Implemente, execute os testes relevantes, confira o caminho de tempo real e
atualize a documentação. Faça um commit por mudança coerente quando o repositório
estiver sob Git. Registre verificações não executadas e o motivo.
