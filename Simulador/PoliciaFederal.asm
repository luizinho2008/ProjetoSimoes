; ==========================================
;               FUGA DA PF
; ==========================================

; Desvia a execuçao inicial diretamente para a tag "main"
jmp main

; ==========================================
; DECLARAÇÃO DE VARIÁVEis
; ==========================================

posF: var #1       ; Posição atual do personagem F na tela (valor linear de 0 a 1199)
posFAnt: var #1    ; Posição anterior de F (usada para apagar o rastro)

linhaF: var #1     ; Linha atual em que F se encontra (1 a 28)
colunaF: var #1    ; Coluna atual em que F se encontra (1 a 38)

; Vetores para armazenar até 10 policiais simultâneos (1 inicial + 9 extras a cada 10 moedas)
qtdPoliciais: var #1   ; Quantidade atual de policiais ativos no jogo
posP: var #10          ; Vetor com as posições lineares de cada policial
posPAnt: var #10       ; Vetor com as posições anteriores de cada policial (para apagar rastro)
linhaP: var #10        ; Vetor com as linhas de cada policial
colunaP: var #10       ; Vetor com as colunas de cada policial

contadorF: var #1      ; Contador interno de ciclos para a velocidade do jogador F
contadorLentoF: var #1 ; Contador externo para regular o atraso de movimento de F

contadorPF: var #1     ; Contador interno de ciclos para a movimentação da polícia
contadorLentoPF: var #1; Contador externo para regular a velocidade dinâmica da polícia
velocidadePF: var #1   ; Valor do atraso da polícia (quanto menor, mais rápida ela fica)

; SISTEMA DE DINHEIRO

posDinheiro: var #1    ; Posição atual onde a moeda ($) está gerada na tela
dinheiroAtivo: var #1  ; Flag de controle: 1 se a moeda está visível, 0 se não há moeda

contadorSpawn: var #1  ; Contador de tempo para nascer uma nova moeda
semente: var #1        ; Semente para geração de números pseudo-aleatórios (posições da moeda)

moedaDezena: var #1    ; Dígito da dezena do placar de moedas (0 a 9)
moedaUnidade: var #1   ; Dígito da unidade do placar de moedas (0 a 9)

titulo: string "Ajude Flavio Bolsonaro a fugir da PF"    ; Texto do título do jogo
capturado: string "VOCE FOI CAPTURADO!"                    ; Mensagem exibida no Game Over
pergunta: string "VOCE DESEJA JOGAR NOVAMENTE? (S/N)"       ; Verifica se quer jogar de novo
labelMoedas: string "MOEDAS:"                              ; Rótulo fixo do placar
labelVorcaro: string "BENCA VORCARO PAI TE AMA"             ; Texto decorativo inferior
msgSaida: string "OBRIGADO POR JOGAR! LULA 13" ; Agradecimento

; ==========================================
; PROGRAMA PRINCIPAL
; ==========================================

main:

    call LimpaTela      ; Limpa todos os caracteres da tela do console
    call Moldura        ; Desenha as bordas do cenário com asteriscos '*'
    call DesenhaTitulo  ; Imprime o título do jogo no topo

    ; Inicializa o jogador F na linha 15, coluna 20 (fórmula: 15*40 + 20 = 620)
    loadn r0, #620
    store posF, r0
    store posFAnt, r0

    loadn r0, #15
    store linhaF, r0

    loadn r0, #20
    store colunaF, r0

    ; Inicializa a quantidade de policiais ativos com 1
    loadn r0, #1
    store qtdPoliciais, r0

    ; Inicializa o Policial P[0] na linha 1, coluna 1 (fórmula: 1*40 + 1 = 41)
    loadn r1, #posP
    loadn r0, #41
    storei r1, r0

    loadn r1, #posPAnt
    storei r1, r0

    loadn r1, #linhaP
    loadn r0, #1
    storei r1, r0

    loadn r1, #colunaP
    loadn r0, #1
    storei r1, r0

    ; Zera todos os contadores de tempo e velocidade
    loadn r0, #0
    store contadorF, r0
    store contadorLentoF, r0
    store contadorPF, r0
    store contadorLentoPF, r0

    ; Inicializa o atraso inicial da polícia (800 ciclos = velocidade inicial mais lenta)
    loadn r0, #800
    store velocidadePF, r0

    ; Inicializa as variáveis do sistema de dinheiro e placar zeradas
    loadn r0, #0
    store dinheiroAtivo, r0
    loadn r0, #0
    store contadorSpawn, r0
    loadn r0, #0
    store moedaDezena, r0
    loadn r0, #0
    store moedaUnidade, r0

    ; Define a semente inicial para o gerador de números aleatórios das moedas
    loadn r0, #73
    store semente, r0

    call DesenhaInicial         ; Desenha o jogador F e o primeiro policial P nas posições iniciais
    call DesenhaContadorMoedas  ; Desenha o HUD de moedas e o texto decorativo na tela

; ==========================================
; LOOP PRINCIPAL DO JOGO
; ==========================================

Jogo:

    call ControlaDinheiro       ; Gerencia o tempo para nascer uma nova moeda no mapa

    ; Verifica se algum dos policiais encostou em F (Game Over)
    call VerificaCapturaGeral

    ; --- CONTROLE DE VELOCIDADE DO JOGADOR F ---
    load r0, contadorF          ; Carrega o contador interno de F
    inc r0                      ; Incrementa o contador
    store contadorF, r0

    loadn r1, #100              ; Compara com o limite de ciclos internos
    cmp r0, r1
    jne VerificaPolicia         ; Se não atingiu, pula para a verificação da polícia

    loadn r0, #0
    store contadorF, r0         ; Reseta o contador interno

    load r0, contadorLentoF     ; Carrega o contador externo de F
    inc r0
    store contadorLentoF, r0

    loadn r1, #150              ; Compara com o limite do contador lento
    cmp r0, r1
    jne VerificaPolicia

    loadn r0, #0
    store contadorLentoF, r0

    call LeTeclado              ; Lê o teclado para mover o jogador F (W, A, S, D)

    ; Verifica captura novamente logo após o movimento do jogador
    call VerificaCapturaGeral

VerificaPolicia:

    ; --- CONTROLE DE VELOCIDADE DA POLÍCIA ---
    load r0, contadorPF         ; Carrega o contador interno da polícia
    inc r0
    store contadorPF, r0

    loadn r1, #100
    cmp r0, r1
    jne ContinuaJogo

    loadn r0, #0
    store contadorPF, r0

    load r0, contadorLentoPF    ; Carrega o contador lento externo da polícia
    inc r0
    store contadorLentoPF, r0

    load r1, velocidadePF       ; Carrega a velocidade dinâmica atual da polícia
    cmp r0, r1                  ; Se ainda não chegou ao atraso, não move (r0 <= r1)
    jle ContinuaJogo

    loadn r0, #0
    store contadorLentoPF, r0   ; Reseta o contador lento (chegou ou passou do atraso)

    call MovimentoPF            ; Atualiza a inteligência artificial e move todos os policiais
    call VerificaCapturaGeral   ; Verifica se a polícia capturou o jogador
    call AtualizaPolicia        ; Redesenha os policiais nas novas posições apagando os rastros

ContinuaJogo:

    jmp Jogo                    ; Retorna ao início do loop principal

; ==========================================
; VERIFICA CAPTURA GERAL (TODOS OS POLICIAIS)
; ==========================================

VerificaCapturaGeral:

    push r0                     ; Salva registradores na pilha
    push r1
    push r2
    push r3
    push r4

    load r0, posF               ; Carrega a posição atual de F em r0
    load r2, qtdPoliciais       ; Carrega quantos policiais estão ativos no jogo
    loadn r3, #0                ; Inicializa o índice do loop em r3 = 0

LoopCaptura:
    cmp r3, r2                  ; Compara índice atual com o total de policiais
    jeq FimVerificaCaptura      ; Se chegou ao fim, nenhum policial pegou o jogador

    loadn r4, #posP             ; Calcula o endereço base do vetor posP
    add r4, r4, r3              ; Soma o índice atual (r3) ao endereço base
    loadi r1, r4                ; Carrega a posição do policial atual em r1

    cmp r0, r1                  ; Compara a posição de F com a posição do policial
    jeq GameOver                ; Se forem iguais, F foi capturado! Vai para Game Over

    inc r3                      ; Incrementa o índice do loop
    jmp LoopCaptura

FimVerificaCaptura:
    pop r4                      ; Restaura os registradores da pilha
    pop r3
    pop r2
    pop r1
    pop r0
    rts                         ; Retorna da sub-rotina

; ==========================================
; LIMPAR TELA
; ==========================================

LimpaTela:

    push r0
    push r1
    push r2

    loadn r0, #' '              ; Carrega o caractere de espaço em branco
    loadn r1, #0                ; Posição inicial da tela (0)
    loadn r2, #1200             ; Total de posições na tela (40 colunas * 30 linhas = 1200)

LimpaLoop:
    outchar r0, r1              ; Imprime espaço na posição atual (r1)
    inc r1                      ; Vai para a próxima posição da tela
    dec r2                      ; Decrementa o contador total de posições
    jnz LimpaLoop               ; Se não chegou a zero, continua limpando

    pop r2
    pop r1
    pop r0
    rts

; ==========================================
; MOLDURA DO CENÁRIO
; ==========================================

Moldura:

    push r0
    push r1
    push r2
    push r3

    loadn r0, #'*'              ; Caracter usado para fazer as paredes da moldura

    ; Desenha a linha superior da moldura (posições 0 a 39)
    loadn r1, #0
    loadn r2, #40

MolduraSuperior:
    outchar r0, r1
    inc r1
    dec r2
    jnz MolduraSuperior

    ; Desenha a linha inferior da moldura (posições 1160 a 1199)
    loadn r1, #1160
    loadn r2, #40

MolduraInferior:
    outchar r0, r1
    inc r1
    dec r2
    jnz MolduraInferior

    ; Desenha as paredes laterais esquerdas e direitas (linhas 1 a 28)
    loadn r1, #40
    loadn r2, #28

MolduraLaterais:
    outchar r0, r1              ; Desenha a lateral esquerda na coluna 0 da linha atual

    loadn r3, #39
    add r3, r3, r1
    outchar r0, r3              ; Desenha a lateral direita na coluna 39 da linha atual

    loadn r3, #40
    add r1, r1, r3              ; Avança para a próxima linha (soma 40)

    dec r2
    jnz MolduraLaterais

    pop r3
    pop r2
    pop r1
    pop r0
    rts

; ==========================================
; DESENHA TÍTULO DO JOGO
; ==========================================

DesenhaTitulo:

    push r0
    push r1
    push r2

    loadn r0, #1                ; Posição inicial onde o título será impresso (linha 0, coluna 1)
    loadn r1, #titulo           ; Endereço da string do título
    loadn r2, #2304             ; Atributo de cor (cor amarela/destacada)

    call ImprimeStr             ; Chama a função que imprime strings na tela

    pop r2
    pop r1
    pop r0
    rts

; ==========================================
; LEITURA DO TECLADO
; ==========================================

LeTeclado:

    push r0
    push r1

    inchar r0                   ; Lê a tecla pressionada no teclado (salva em r0)

    ; Compara se a tecla é 'w' ou 'W' (cima)
    loadn r1, #'w'
    cmp r0, r1
    jeq TeclaCima

    loadn r1, #'W'
    cmp r0, r1
    jeq TeclaCima

    ; Compara se a tecla é 's' ou 'S' (baixo)
    loadn r1, #'s'
    cmp r0, r1
    jeq TeclaBaixo

    loadn r1, #'S'
    cmp r0, r1
    jeq TeclaBaixo

    ; Compara se a tecla é 'a' ou 'A' (esquerda)
    loadn r1, #'a'
    cmp r0, r1
    jeq TeclaEsquerda

    loadn r1, #'A'
    cmp r0, r1
    jeq TeclaEsquerda

    ; Compara se a tecla é 'd' ou 'D' (direita)
    loadn r1, #'d'
    cmp r0, r1
    jeq TeclaDireita

    loadn r1, #'D'
    cmp r0, r1
    jeq TeclaDireita

    jmp FimTeclado              ; Se nenhuma tecla válida foi pressionada, sai

TeclaCima:
    call Cima
    jmp FimTeclado

TeclaBaixo:
    call Baixo
    jmp FimTeclado

TeclaEsquerda:
    call Esquerda
    jmp FimTeclado

TeclaDireita:
    call Direita

FimTeclado:
    pop r1
    pop r0
    rts

; ==========================================
; MOVIMENTAÇÃO DO JOGADOR F
; ==========================================

Cima:

    push r0
    push r1

    load r0, linhaF             ; Carrega a linha atual de F
    loadn r1, #1                ; Limite superior da arena (linha 1)
    cmp r0, r1
    jeq FimMoveF                ; Se já estiver na borda superior, não faz nada

    dec r0                      ; Subtrai 1 da linha (move para cima)
    store linhaF, r0

    load r0, posF               ; Carrega a posição linear atual de F
    loadn r1, #40               ; Tamanho de uma linha na tela
    sub r0, r0, r1              ; Subtrai 40 unidades (sobe uma linha na memória de vídeo)
    store posF, r0

    call AtualizaPolitico       ; Atualiza a tela apagando o rastro e desenhando o jogador

FimMoveF:
    pop r1
    pop r0
    rts

Baixo:

    push r0
    push r1

    load r0, linhaF             ; Carrega a linha atual de F
    loadn r1, #28               ; Limite inferior da arena (linha 28)
    cmp r0, r1
    jeq FimMoveF

    inc r0                      ; Soma 1 à linha (move para baixo)
    store linhaF, r0

    load r0, posF               ; Carrega a posição linear atual
    loadn r1, #40
    add r0, r0, r1              ; Soma 40 unidades (desce uma linha na memória de vídeo)
    store posF, r0

    call AtualizaPolitico

    pop r1
    pop r0
    rts

Esquerda:

    push r0
    push r1

    load r0, colunaF            ; Carrega a coluna atual de F
    loadn r1, #1                ; Limite esquerdo da arena (coluna 1)
    cmp r0, r1
    jeq FimEsquerdaF

    dec r0                      ; Subtrai 1 da coluna (move para a esquerda)
    store colunaF, r0

    load r0, posF               ; Carrega a posição linear atual
    dec r0                      ; Subtrai 1 unidade (move uma coluna para a esquerda)
    store posF, r0

    call AtualizaPolitico

FimEsquerdaF:
    pop r1
    pop r0
    rts

Direita:

    push r0
    push r1

    load r0, colunaF            ; Carrega a coluna atual de F
    loadn r1, #38               ; Limite direito da arena (coluna 38)
    cmp r0, r1
    jeq FimDireitaF

    inc r0                      ; Soma 1 à coluna (move para a direita)
    store colunaF, r0

    load r0, posF               ; Carrega a posição linear atual
    inc r0                      ; Soma 1 unidade (move uma coluna para a direita)
    store posF, r0

    call AtualizaPolitico

FimDireitaF:
    pop r1
    pop r0
    rts

; ==========================================
; VERIFICA SE A POSIÇÃO JÁ TEM OUTRO POLICIAL
; Entrada: r0 = posição candidata, r6 = índice do policial atual
; Saída: r0 = 1 se ocupada, 0 se livre
; ==========================================

PosicaoOcupadaPF:

    push r1
    push r2
    push r3
    push r4

    load r2, qtdPoliciais       ; Carrega o total de policiais ativos
    loadn r3, #0                ; Inicializa o contador do loop em 0

LoopOcupada:
    cmp r3, r2                  ; Compara o índice atual com o total
    jeq PosicaoLivrePF          ; Se terminou o loop, a posição está livre

    cmp r3, r6                  ; Verifica se o índice comparado é o próprio policial atual
    jeq ProxOcupada             ; Se for ele mesmo, pula a verificação

    loadn r4, #posP             ; Endereço base do vetor de posições dos policiais
    add r4, r4, r3              ; Soma o índice do loop
    loadi r1, r4                ; Carrega a posição do outro policial

    cmp r0, r1                  ; Compara a posição candidata com a posição do outro policial
    jeq PosicaoEmUsoPF          ; Se forem iguais, a posição está ocupada

ProxOcupada:
    inc r3
    jmp LoopOcupada

PosicaoEmUsoPF:
    loadn r0, #1                ; Retorna 1 (ocupado)
    pop r4
    pop r3
    pop r2
    pop r1
    rts

PosicaoLivrePF:
    loadn r0, #0                ; Retorna 0 (livre)
    pop r4
    pop r3
    pop r2
    pop r1
    rts

; ==========================================
; MOVIMENTAÇÃO DA POLÍCIA (TODOS OS POLICIAIS)
; ==========================================

MovimentoPF:

    push r0
    push r1
    push r2
    push r3
    push r4
    push r5
    push r6

    load r5, qtdPoliciais       ; Carrega a quantidade de policiais ativos
    loadn r6, #0                ; r6 guarda o índice do policial que está se movendo (começa em 0)

LoopMovimentoPF:
    cmp r6, r5                  ; Compara o índice atual com o total de policiais
    jeq FimTodosMovimentosPF    ; Se processou todos, encerra a movimentação

    ; Calcula a distância vertical absoluta |linhaP[r6] - linhaF| armazenando em r2
    loadn r4, #linhaP
    add r4, r4, r6
    loadi r0, r4

    load r1, linhaF
    cmp r0, r1
    jgr DistVertPMaior

    sub r2, r1, r0
    jmp CalcDistHoriz

DistVertPMaior:
    sub r2, r0, r1

CalcDistHoriz:
    ; Calcula a distância horizontal absoluta |colunaP[r6] - colunaF| armazenando em r3
    loadn r4, #colunaP
    add r4, r4, r6
    loadi r0, r4

    load r1, colunaF
    cmp r0, r1
    jgr DistHorizPMaior

    sub r3, r1, r0
    jmp EscolheEixoPF

DistHorizPMaior:
    sub r3, r0, r1

EscolheEixoPF:
    ; Compara as distâncias: se a distância horizontal for maior que a vertical, tenta mover na horizontal primeiro
    cmp r3, r2
    jgr TentaHorizontal

    ; Caso contrário, tenta mover na vertical primeiro
    call TentaVertical
    loadn r1, #0
    cmp r0, r1
    jne ProximoMovimentoPF      ; Se moveu com sucesso, vai para o próximo policial

    call TentaHorizontalRotina  ; Se não conseguiu na vertical, tenta na horizontal
    jmp ProximoMovimentoPF

TentaHorizontal:
    call TentaHorizontalRotina  ; Tenta mover na horizontal primeiro
    loadn r1, #0
    cmp r0, r1
    jne ProximoMovimentoPF

    call TentaVertical          ; Se não conseguiu na horizontal, tenta na vertical

ProximoMovimentoPF:
    inc r6                      ; Incrementa o índice para o próximo policial
    jmp LoopMovimentoPF

FimTodosMovimentosPF:
    pop r6
    pop r5
    pop r4
    pop r3
    pop r2
    pop r1
    pop r0
    rts

; Sub-rotina: Tenta mover o policial atual na direção vertical
; Retorna r0 = 1 se moveu, 0 se não moveu
TentaVertical:

    push r1
    push r2
    push r3
    push r4

    loadn r3, #linhaP
    add r3, r3, r6
    loadi r0, r3

    load r1, linhaF
    cmp r0, r1
    jeq SemMovVertical          ; Se já está na mesma linha, não faz nada verticalmente

    jgr SobePF                  ; Se a linha do policial for maior que a do jogador, sobe

    ; Desce o policial P[r6]
    loadn r2, #28
    cmp r0, r2
    jeq SemMovVertical

    inc r0
    mov r4, r0                  ; Armazena temporariamente a nova linha candidata em r4

    loadn r3, #posP
    add r3, r3, r6
    loadi r0, r3
    loadn r1, #40
    add r0, r0, r1              ; Calcula a nova posição linear na linha de baixo

    push r0
    call PosicaoOcupadaPF       ; Verifica se outro policial ocupa essa posição
    loadn r1, #0
    cmp r0, r1
    pop r0
    jne SemMovVertical          ; Se estiver ocupado, aborta o movimento

    storei r3, r0               ; Salva a nova posição linear no vetor posP
    loadn r3, #linhaP
    add r3, r3, r6
    storei r3, r4               ; Salva a nova linha no vetor linhaP

    loadn r0, #1                ; Retorna sucesso (1)
    pop r4
    pop r3
    pop r2
    pop r1
    rts

SobePF:
    loadn r2, #1
    cmp r0, r2
    jeq SemMovVertical

    dec r0
    mov r4, r0                  ; Armazena a nova linha candidata

    loadn r3, #posP
    add r3, r3, r6
    loadi r0, r3
    loadn r1, #40
    sub r0, r0, r1              ; Calcula a nova posição linear na linha de cima

    push r0
    call PosicaoOcupadaPF
    loadn r1, #0
    cmp r0, r1
    pop r0
    jne SemMovVertical

    storei r3, r0
    loadn r3, #linhaP
    add r3, r3, r6
    storei r3, r4

    loadn r0, #1
    pop r4
    pop r3
    pop r2
    pop r1
    rts

SemMovVertical:
    loadn r0, #0                ; Retorna falha/sem movimento (0)
    pop r4
    pop r3
    pop r2
    pop r1
    rts

; Sub-rotina: Tenta mover o policial atual na direção horizontal
; Retorna r0 = 1 se moveu, 0 se não moveu
TentaHorizontalRotina:

    push r1
    push r2
    push r3
    push r4

    loadn r3, #colunaP
    add r3, r3, r6
    loadi r0, r3

    load r1, colunaF
    cmp r0, r1
    jeq SemMovHorizontal        ; Se já está na mesma coluna, não faz nada horizontalmente

    jgr EsquerdaPF              ; Se a coluna do policial for maior que a do jogador, vai para a esquerda

    ; Move o policial para a direita P[r6]
    loadn r2, #38
    cmp r0, r2
    jeq SemMovHorizontal

    inc r0
    mov r4, r0                  ; Guarda a nova coluna candidata

    loadn r3, #posP
    add r3, r3, r6
    loadi r0, r3
    inc r0                      ; Calcula a nova posição linear para a direita

    push r0
    call PosicaoOcupadaPF
    loadn r1, #0
    cmp r0, r1
    pop r0
    jne SemMovHorizontal

    storei r3, r0               ; Salva a nova posição linear
    loadn r3, #colunaP
    add r3, r3, r6
    storei r3, r4               ; Salva a nova coluna no vetor colunaP

    loadn r0, #1                ; Retorna sucesso (1)
    pop r4
    pop r3
    pop r2
    pop r1
    rts

EsquerdaPF:
    loadn r2, #1
    cmp r0, r2
    jeq SemMovHorizontal

    dec r0
    mov r4, r0

    loadn r3, #posP
    add r3, r3, r6
    loadi r0, r3
    dec r0                      ; Calcula a nova posição linear para a esquerda

    push r0
    call PosicaoOcupadaPF
    loadn r1, #0
    cmp r0, r1
    pop r0
    jne SemMovHorizontal

    storei r3, r0
    loadn r3, #colunaP
    add r3, r3, r6
    storei r3, r4

    loadn r0, #1
    pop r4
    pop r3
    pop r2
    pop r1
    rts

SemMovHorizontal:
    loadn r0, #0
    pop r4
    pop r3
    pop r2
    pop r1
    rts

; ==========================================
; ATUALIZA JOGADOR F NA TELA
; ==========================================

AtualizaPolitico:

    push r0
    push r1

    load r1, posFAnt              ; Carrega a posição anterior onde F estava
    call VerificaPosicao          ; Apaga o caractere antigo (ou redesenha moeda se houver)

    call VerificaColeta           ; Verifica se F passou por cima de uma moeda para coletá-la

    loadn r0, #'F'                ; Carrega o caractere 'F' representando o jogador
    load r1, posF                 ; Carrega a nova posição atual de F
    outchar r0, r1                ; Desenha o 'F' na tela

    load r0, posF
    store posFAnt, r0             ; Atualiza a posição anterior com a posição atual

    pop r1
    pop r0
    rts

; ==========================================
; ATUALIZA TODOS OS POLICIAIS NA TELA
; ==========================================

AtualizaPolicia:

    push r0
    push r1
    push r2
    push r3
    push r4

    load r2, qtdPoliciais         ; Carrega o total de policiais ativos
    loadn r3, #0

    ; Primeiro loop: apaga os rastros antigos de todos os policiais
LoopApagaP:
    cmp r3, r2
    jeq IniciaDesenhoP

    loadn r4, #posPAnt
    add r4, r4, r3
    loadi r1, r4
    call VerificaPosicao          ; Limpa a posição anterior de cada policial

    inc r3
    jmp LoopApagaP

    ; Segundo loop: desenha todos os policiais nas novas posições
IniciaDesenhoP:
    loadn r3, #0

LoopDesenhaP:
    cmp r3, r2
    jeq SaiAtualizaP

    load r0, posF                 ; Evita desenhar o policial em cima do jogador F caso ocupem o mesmo espaço
    loadn r4, #posP
    add r4, r4, r3
    loadi r1, r4
    cmp r0, r1
    jeq SaiAtualizaP

    loadn r0, #'P'                ; Carrega o caractere 'P' da polícia
    outchar r0, r1                ; Desenha o 'P' na nova posição

    loadn r4, #posPAnt
    add r4, r4, r3
    storei r4, r1                 ; Atualiza o vetor posPAnt com a nova posição

    inc r3
    jmp LoopDesenhaP

SaiAtualizaP:
    pop r4
    pop r3
    pop r2
    pop r1
    pop r0
    rts

; ==========================================
; VERIFICA POSIÇÃO (APAGA RASTRO E PRESERVA $)
; Entrada: r1 = posição anterior a ser verificada/limpa
; ==========================================

VerificaPosicao:

    push r0
    push r2
    push r3

    ; Protege a linha superior (0 a 39) para não apagar o título/moldura
    loadn r3, #0
    add r3, r3, r1

    loadn r2, #40
    cmp r3, r2
    jle NaoApagaPos

    ; Protege a linha inferior (1160 a 1199) para não apagar o HUD/placar
    loadn r2, #1160
    cmp r3, r2
    jgr NaoApagaPos

VerificaColunaPos:
    loadn r2, #40
    cmp r3, r2
    jle TestaColunaPos

    sub r3, r3, r2
    jmp VerificaColunaPos

TestaColunaPos:
    ; Protege as colunas 0 e 39 (bordas laterais da moldura)
    loadn r2, #0
    cmp r3, r2
    jeq NaoApagaPos

    loadn r2, #39
    cmp r3, r2
    jeq NaoApagaPos

    ; Limpa a célula desenhando um espaço em branco
    loadn r0, #' '
    outchar r0, r1

    ; Se houver uma moeda ativa exatamente nessa célula, redesenha o símbolo '$' para não sumir
    load r0, dinheiroAtivo
    loadn r2, #1
    cmp r0, r2
    jne NaoApagaPos

    load r0, posDinheiro
    cmp r0, r1
    jne NaoApagaPos

    loadn r0, #'$'                ; Símbolo da moeda
    loadn r2, #2560               ; Atributo de cor verde-lima para a moeda
    add r0, r0, r2
    outchar r0, r1

NaoApagaPos:
    pop r3
    pop r2
    pop r0
    rts

; ==========================================
; DESENHO INICIAL DOS PERSONAGENS
; ==========================================

DesenhaInicial:

    push r0
    push r1
    push r2

    loadn r0, #'F'
    load r1, posF
    outchar r0, r1                ; Desenha o jogador F na posição inicial

    loadn r0, #'P'
    loadn r2, #posP
    loadi r1, r2
    outchar r0, r1                ; Desenha o primeiro policial P na posição inicial

    pop r2
    pop r1
    pop r0
    rts

; ==========================================
; SISTEMA DE CONTROLE DE DINHEIRO (SPAWN)
; ==========================================

ControlaDinheiro:

    push r0
    push r1

    load r0, dinheiroAtivo
    loadn r1, #1
    cmp r0, r1
    jeq FimControleDinheiro       ; Se já existe moeda ativa na tela, não faz nada

    load r0, contadorSpawn
    inc r0
    store contadorSpawn, r0

    loadn r1, #5000               ; Tempo de espera para nascer uma nova moeda
    cmp r0, r1
    jne FimControleDinheiro

    loadn r0, #0
    store contadorSpawn, r0

    call GeraDinheiro             ; Gera uma nova moeda em posição aleatória válida

FimControleDinheiro:
    pop r1
    pop r0
    rts

; ==========================================
; GERA DINHEIRO EM POSIÇÃO ALEATÓRIA VÁLIDA
; ==========================================

GeraDinheiro:

    push r0
    push r1
    push r2
    push r3
    push r4
    push r5

    loadn r5, #32                 ; Número máximo de tentativas para evitar colisão com personagens

TentativaMoeda:
    ; Atualiza a semente usando congruência linear: (semente + 137) mod 1064
    load r0, semente
    loadn r1, #137
    add r0, r0, r1

    loadn r1, #1063
    cmp r0, r1
    jle SementeOK

    loadn r1, #1064
    sub r0, r0, r1

SementeOK:
    store semente, r0

    ; Divide o número aleatório por 38 para achar a linha (0 a 27) e coluna (0 a 37)
    loadn r2, #0

CalculaLinha:
    loadn r1, #38
    cmp r0, r1
    jle CalculaPosicao

    sub r0, r0, r1
    inc r2
    jmp CalculaLinha

CalculaPosicao:
    inc r0                        ; Ajusta coluna interna (1 a 38)
    inc r2                        ; Ajusta linha interna (1 a 28)

    ; Calcula a posição linear exata na memória de vídeo (linha * 40 + coluna)
    loadn r1, #0
    loadn r3, #0
    loadn r4, #40

MultiplicaLinha:
    cmp r3, r2
    jeq FinalizaPosicao

    add r1, r1, r4
    inc r3
    jmp MultiplicaLinha

FinalizaPosicao:
    add r1, r1, r0
    store posDinheiro, r1

    ; Verifica se a posição gerada coincide com o jogador F
    load r0, posF
    cmp r0, r1
    jeq ProximaTentativaMoeda

    ; Verifica se a posição gerada coincide com algum dos policiais
    load r2, qtdPoliciais
    loadn r3, #0
VerificaColisaoMoedaP:
    cmp r3, r2
    jeq MoedaPosicaoLivre

    loadn r4, #posP
    add r4, r4, r3
    loadi r0, r4
    cmp r0, r1
    jeq ProximaTentativaMoeda

    inc r3
    jmp VerificaColisaoMoedaP

MoedaPosicaoLivre:
    ; Ativa a moeda e desenha o símbolo '$' com cor verde-lima
    loadn r0, #1
    store dinheiroAtivo, r0

    loadn r0, #'$'
    loadn r2, #2560               ; Atributo de cor verde-lima
    add r0, r0, r2

    load r1, posDinheiro
    outchar r0, r1

    jmp FimGeraDinheiro

ProximaTentativaMoeda:
    dec r5
    jnz TentativaMoeda

    loadn r0, #0
    store dinheiroAtivo, r0

FimGeraDinheiro:
    pop r5
    pop r4
    pop r3
    pop r2
    pop r1
    pop r0
    rts

; ==========================================
; VERIFICA COLETA DE DINHEIRO PELO JOGADOR
; ==========================================

VerificaColeta:

    push r0
    push r1

    load r0, dinheiroAtivo
    loadn r1, #1
    cmp r0, r1
    jne FimColeta                 ; Se não há moeda ativa, sai

    load r0, posF
    load r1, posDinheiro
    cmp r0, r1
    jne FimColeta                 ; Se F não está na mesma posição da moeda, sai

    ; Desativa a moeda coletada
    loadn r0, #0
    store dinheiroAtivo, r0

    ; --- AUMENTA A VELOCIDADE DA POLÍCIA A CADA MOEDA COLETADA ---
    load r0, velocidadePF
    loadn r1, #20                ; Reduz 20 unidades no atraso a cada moeda
    sub r0, r0, r1

    ; Define um limite mínimo para a polícia não ficar rápida demais (limite #20)
    loadn r1, #20
    cmp r0, r1
    jgr SalvaVelocidadePF         ; Se r0 > 20, usa o valor calculado
    loadn r0, #20               ; Senão, trava no piso de 20

SalvaVelocidadePF:
    store velocidadePF, r0
    ; --------------------------------------------------

    ; Incrementa o dígito da unidade das moedas
    load r0, moedaUnidade
    inc r0

    loadn r1, #10
    cmp r0, r1
    jne AtualizaUnidade           ; Se unidade < 10, apenas atualiza

    loadn r0, #0
    store moedaUnidade, r0

    ; Incrementa o dígito da dezena das moedas
    load r0, moedaDezena
    inc r0

    loadn r1, #10
    cmp r0, r1
    jne AtualizaDezena            ; Se dezena < 10, atualiza

    ; Se chegou a 100 moedas, trava o placar em 99 (modo infinito)
    loadn r0, #9
    store moedaDezena, r0
    loadn r0, #9
    store moedaUnidade, r0
    jmp AtualizaHUD

AtualizaDezena:
    store moedaDezena, r0
    call AdicionaPolicial         ; A cada 10 moedas, adiciona um novo policial na tela!
    jmp AtualizaHUD

AtualizaUnidade:
    store moedaUnidade, r0

AtualizaHUD:
    call DesenhaContadorMoedas    ; Atualiza o placar visual na tela

FimColeta:
    pop r1
    pop r0
    rts

; ==========================================
; ADICIONA NOVO POLICIAL (A CADA 10 MOEDAS)
; ==========================================

AdicionaPolicial:

    push r0
    push r1
    push r2
    push r3

    load r0, qtdPoliciais
    loadn r1, #10
    cmp r0, r1
    jeq FimAdicionaPolicial       ; Limite máximo de 10 policiais no vetor

    ; Escolhe um dos 4 cantos da tela baseado no índice (r0 mod 4) para o novo policial nascer
    load r1, qtdPoliciais
LoopMod4:
    loadn r2, #4
    cmp r1, r2
    jle TestaCanto0
    sub r1, r1, r2
    jmp LoopMod4

TestaCanto0:
    loadn r2, #0
    cmp r1, r2
    jeq CantoSupEsq
    loadn r2, #4
    cmp r1, r2
    jeq CantoSupEsq

    loadn r2, #1
    cmp r1, r2
    jeq CantoSupDir

    loadn r2, #2
    cmp r1, r2
    jeq CantoInfEsq

    ; Canto Inferior Direito (linha 28, coluna 38 -> 28*40 + 38 = 1158)
    loadn r1, #28
    loadn r2, #38
    loadn r3, #1158
    jmp SalvaNovoPolicial

CantoSupEsq:
    ; Canto Superior Esquerdo (linha 1, coluna 1 -> 41)
    loadn r1, #1
    loadn r2, #1
    loadn r3, #41
    jmp SalvaNovoPolicial

CantoSupDir:
    ; Canto Superior Direito (linha 1, coluna 38 -> 1*40 + 38 = 78)
    loadn r1, #1
    loadn r2, #38
    loadn r3, #78
    jmp SalvaNovoPolicial

CantoInfEsq:
    ; Canto Inferior Esquerdo (linha 28, coluna 1 -> 28*40 + 1 = 1121)
    loadn r1, #28
    loadn r2, #1
    loadn r3, #1121

SalvaNovoPolicial:
    ; Salva a linha do novo policial no vetor linhaP
    loadn r0, #linhaP
    load r2, qtdPoliciais
    add r0, r0, r2
    storei r0, r1

    ; Recupera a coluna correspondente à posição gerada
    loadn r0, #41
    cmp r3, r0
    jeq Coluna1
    loadn r0, #1121
    cmp r3, r0
    jeq Coluna1
    loadn r2, #38
    jmp GravaColunaPos

Coluna1:
    loadn r2, #1

GravaColunaPos:
    ; Salva a coluna, posição linear e posição anterior nos respectivos vetores
    loadn r0, #colunaP
    load r1, qtdPoliciais
    add r0, r0, r1
    storei r0, r2

    loadn r0, #posP
    add r0, r0, r1
    storei r0, r3

    loadn r0, #posPAnt
    add r0, r0, r1
    storei r0, r3

    ; Desenha o novo policial 'P' imediatamente na tela
    loadn r0, #'P'
    outchar r0, r3

    ; Incrementa a quantidade total de policiais ativos
    inc r1
    store qtdPoliciais, r1

FimAdicionaPolicial:
    pop r3
    pop r2
    pop r1
    pop r0
    rts

; ==========================================
; DESENHA CONTADOR DE MOEDAS E HUD
; ==========================================

DesenhaContadorMoedas:

    push r0
    push r1
    push r2

    ; Imprime o texto "MOEDAS:" em rosa (256) na posição 1162
    loadn r0, #1162
    loadn r1, #labelMoedas
    loadn r2, #256
    call ImprimeStr

    ; Imprime o dígito da dezena na posição 1170
    load r0, moedaDezena
    loadn r1, #'0'
    add r0, r0, r1
    loadn r2, #256
    add r0, r0, r2
    loadn r1, #1170
    outchar r0, r1

    ; Imprime o dígito da unidade na posição 1171
    load r0, moedaUnidade
    loadn r1, #'0'
    add r0, r0, r1
    loadn r2, #256
    add r0, r0, r2
    loadn r1, #1171
    outchar r0, r1

    ; Imprime o texto decorativo "BENCA VORCARO PAI TE AMA" em amarelo (2816) na posição 1174
    loadn r0, #1174
    loadn r1, #labelVorcaro
    loadn r2, #2816
    call ImprimeStr

    pop r2
    pop r1
    pop r0
    rts

; ==========================================
; TELA DE GAME OVER
; ==========================================

GameOver:
    call LimpaTela

    loadn r0, #410                ; Posição centralizada aproximada na tela
    loadn r1, #capturado          ; String de captura ("VOCE FOI CAPTURADO!")
    loadn r2, #2304               ; Cor de destaque para o texto

    call ImprimeStr               ; Imprime a mensagem de Game Over
    
    loadn r0, #602                ; Posição centralizada aproximada na tela
    loadn r1, #pergunta         ; String de captura ("VOCE DESEJA JOGAR NOVAMENTE? (S/N)")
    loadn r2, #2816               ; Cor de destaque para o texto
    
    call ImprimeStr               ; Imprime a pergunta se quer jogar de novo
    
AguardaTecla:
    inchar r5
    
    loadn r3, #'s'
    cmp r3, r5
    jeq main
    
    loadn r3, #'n'
    cmp r3, r5
    jeq FimDeJogo
    
    loadn r3, #'S'
    cmp r3, r5
    jeq main
    
    loadn r3, #'N'
    cmp r3, r5
    jeq FimDeJogo

    jmp AguardaTecla
    
FimDeJogo:
    call LimpaTela
    
    loadn r0, #566
    loadn r1, #msgSaida 
    loadn r2, #256
    
    call ImprimeStr
    halt
    
; ==========================================
; SUB-ROTINA: IMPRIME STRING NA TELA
; Entrada: r0 = posição inicial, r1 = endereço da string, r2 = cor/atributo
; ==========================================

ImprimeStr:

    push r0
    push r1
    push r2
    push r3
    push r4

    loadn r3, #'\0'               ; Caractere nulo que marca o fim da string

ImprimeLoop:
    loadi r4, r1                  ; Carrega o caractere atual da string apontada por r1

    cmp r4, r3                    ; Compara se chegou ao fim da string ('\0')
    jeq ImprimeFim

    add r4, r2, r4                ; Soma o caractere com o atributo de cor
    outchar r4, r0                ; Imprime o caractere colorido na posição r0 da tela

    inc r0                        ; Avança para a próxima posição na tela
    inc r1                        ; Avança para o próximo caractere da string

    jmp ImprimeLoop

ImprimeFim:
    pop r4
    pop r3
    pop r2
    pop r1
    pop r0
    rts