# Fuga da PF + Simulador ICMC
# Link do Vídeo: https://www.youtube.com/watch?v=KfhKFMIXLto

Este repositório reúne dois arquivos ligados à arquitetura **do Processador ICMC/USP**, um processador didático usado em disciplinas de Arquitetura de Computadores:

1. **`PoliciaFederal.asm`**: um jogo escrito em Assembly Ahmes. O jogador controla a letra `F` e foge de policiais `P` numa tela de texto de 40 colunas por 30 linhas, coletando moedas `$`.
2. **`simple_simulator_template.c`**: um simulador em C que executa, ciclo a ciclo, programas Ahmes gravados no arquivo `cpuram.mif`.
3. **`JogoPF.c`**: um simulador em C que executa, ciclo a ciclo, o jogo que foi feito em Assembly`.

> Ajuste os nomes dos arquivos acima para os nomes reais no seu repositório.

## Sumário

- [Como o jogo funciona](#como-o-jogo-funciona)
- [Controles](#controles)
- [Como o simulador funciona](#como-o-simulador-funciona)
- [Requisitos](#requisitos)
- [Como executar](#como-executar)
- [Formato do arquivo cpuram.mif](#formato-do-arquivo-cpuramMIF)

## Como o jogo funciona

- **Personagens:** `F` é o jogador e `P` são os policiais. O cenário é uma moldura de asteriscos `*`.
- **Movimento do jogador:** as teclas W, A, S e D movem o `F` sem sair da moldura.
- **Perseguição:** a cada intervalo de tempo, cada policial escolhe primeiro o eixo com maior distância até o jogador e, se a casa estiver bloqueada, tenta o outro eixo. Policiais não ocupam a mesma célula.
- **Moedas:** uma moeda `$` aparece em posição pseudoaleatória, gerada por um gerador congruencial linear simples. Passar por cima dela coleta a moeda.
- **Dificuldade progressiva:** cada moeda coletada reduz o atraso da polícia em 500 ciclos, até um piso de 2000. A cada 10 moedas surge um novo policial, em um dos quatro cantos da tela.
- **Placar:** o HUD na parte inferior mostra `MOEDAS:` com dois dígitos, travado em 99.
- **Fim de jogo:** se um policial ocupa a mesma posição do `F`, aparece `VOCE FOI CAPTURADO!` e o processador para com `halt`.

## Controles

| Tecla | Ação |
|-------|------|
| `W` / `w` | Cima |
| `A` / `a` | Esquerda |
| `S` / `s` | Baixo |
| `D` / `d` | Direita |

Quando o programa para (`HALT` ou fim de jogo), o simulador aguarda uma tecla:

- `r`: reinicia o programa.
- `q`: encerra o simulador.

Como o terminal volta ao modo normal após a leitura não bloqueante, é preciso pressionar **Enter** depois da tecla.

## Como o simulador funciona

O `simple_simulator_template.c` modela a CPU Ahmes como uma máquina de estados com os estados `RESET`, `FETCH`, `DECODE`, `EXECUTE`, `EXECUTE2` e `HALTED`. A cada iteração do laço principal ele:

1. Aplica as cargas de registradores (`LoadIR`, `LoadPC`, `LoadSP` etc.).
2. Decodifica os campos `rx`, `ry` e `rz` do IR.
3. Simula os multiplexadores `Mux1` a `Mux6`, que escolhem a origem de cada dado.
4. Executa a operação na ULA e atualiza os flags em `FR`.

Componentes principais:

- **Memória:** vetor `MEMORY` de 32768 posições de 16 bits, usado para programa, dados e a memória de vídeo.
- **Registradores:** `reg[0]` a `reg[7]`, além de PC, IR, SP, MAR e FR.
- **ULA:** soma (com ou sem carry), subtração, multiplicação, divisão, resto, AND, OR, XOR, NOT e CMP.
- **Entrada e saída:** `OUTCHAR` imprime com `printf`. `INCHAR` lê uma tecla sem bloquear, usando `kbhit()` implementada com `termios`.

## Requisitos

- Um compilador C com suporte a C99 (por exemplo, `gcc`).
- Sistema Unix-like (Linux ou macOS). A função `kbhit()` usa `termios`, `fcntl` e `unistd.h`, que não existem no Windows nativo. No Windows, use WSL.
- Para gerar o `cpuram.mif` a partir de `PoliciaFederal.asm`, é necessário o **montador Ahmes** da sua disciplina. Ele não faz parte deste repositório.

## Como executar

### 1. Montar o programa

Use o montador Ahmes para converter `PoliciaFederal.asm` em `cpuram.mif`.

### 2. Compilar o simulador

```bash
gcc simple_simulator_template.c -O3 -march=native -o simulador -Wall -lm
```

A opção `-lm` é necessária porque o código usa `pow` da biblioteca `math.h`.

### 3. Executar

Coloque `cpuram.mif` no mesmo diretório do executável, pois o simulador abre o arquivo pelo nome fixo `cpuram.mif`:

```bash
./simulador
```
Para o jogo, a mesma coisa:
```bash
gcc JogoPF.c -o jogo
./jogo
```

## Formato do arquivo cpuram.mif

O simulador procura a primeira linha que contém `0:` e lê as instruções a partir dali, uma por token, até 32768 posições. Cada instrução deve ter a forma `endereço:` seguido de **16 bits binários, sem espaços**, por exemplo:

```
0:1100000000010100
```

O programa deve começar no endereço `0`, pois o `RESET` posiciona o PC em zero. Como a memória é finita, termine o programa com um salto para o próprio fim (um `jmp` em laço), para evitar que o PC ultrapasse o limite e encerre a execução.
