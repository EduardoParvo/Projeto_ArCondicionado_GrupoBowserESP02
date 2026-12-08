
# requisitos.md

## 1. Problema
 Os professores relatam perderem frequentemente o controle, ou ficarem sem pilhas, ocasionando na oscilacao entre calor e frio extremo dentro da sala de aula, alem de constantemente esquecerem o ar condicionado ligado, gastando muita energia.

## 2. Partes Interessadas
 ### Alunos:
  Diretamente afetados por conta do desconforto com frio e calor.

 ### Professor: 
  Sente desconforto com a temperatura e deseja maior praticidade ao regular a temperatura para nao atrapalhar suas aulas.

 ### Equipe Tecnica Senai: 
  Se beneficia ao evitar gasto de energia ao esquecer o ar-condicionado ligado.

## 3. Requisitos Funcionais (RF)

 ### (RF01) 
  Deve ter 3 botoes, Ligar/Desligar ar condicionado, aumentar/diminuir temperatura e aumentar/diminuir timer.
 
 ### (RF02)
  Deve acender um LED Verde quando o ar condicionado ligar e quando conectar no WiFi.

 ### (RF03)
  Deve mostrar no LCD a temperatura externa, a temperatura da sala e a temperatura do ar condicionado.

 ### (RF04)
  Deve acender um LED vermelho quando o ar condicionado desligar e quando desconectar do WiFi.

 ### (RF05)
  Deve ter um sensor para verificar a temperatura da sala.

 ### (RF06)
  Deve ter um LED infravermelho para comunicacao com o ar condicionado.

 ### (RF07)
  Deve desligar o ar condicionado apos passar um certo tempo desde que esta ligado.

 ### (RF08)
  Deve ter um timer configuravel.

## 4. Requisitos Nao Funcionais (RNF)

 ### (RNF01)
  Botao deve ser responsivo (Mandar comando pro ar condicionado em ate 1s).

 ### (RNF02)
  Apenas um botao e necessario para definicao das temperaturas de preferencia do professor.

 ### (RNF03)
  Apenas um botao e necessario para definicao do timer conforme a vontade do professor.
 
 ### (RNF04)
  Apenas um botao e necessario para ligar/desligar o ar condicionado.

 ### (RNF05)
  Estar disponivel para recebimento de comandos 99% do tempo.

 ### (RNF06)
  Deve conseguir se comunicar com o ar condicionado da mesa do professor.
 
## 5. Regras de Negocio (RN)

 ### (RN01)
  Somente os professores em sala de aula devem ter acesso para controlar o ar condicionado.

 ### (RN02)
  Deve permanecer fixo a mesa do professor.

 ### (RN03)
  Deve avisar quando a temperatura do ar condicionado chega ao seu limite (minimo ou maximo).

## 6. Historias do Usuario

 ### 6.1
  "Como Professor, quero um controle fixo a minha mesa, para eu nao perde-lo de vista e nao conseguir usar o ar condicionado"

 ### 6.2
  "Como Professor, quero que o ar condicionado desligue automaticamente, para ele nao ser esquecido ligado."

 ### 6.3
  "Como Aluno, quero que o ar condicionado esteja estabilizado, para que ele nao oscile entre temperaturas extremas."

 ### 6.4
  "Como Equipe Tecnica do Senai, queremos que o ar condicionado desligue automaticamente apos as aulas, para que nao ocorra desperdicios de energia."

## 7. Diagrama da arquitetura
flowchart TD
    A([Início]) --> B[Ligar ESP32]
    B --> C["Esperar o LED Verde parar de piscar<br/>(Conectado e carregando)"]
    C --> D{Apertou o botão de ligar?}
    D -- Não --> E["Mantém a tela do LCD desligada,<br/>esperando apertar o botão ligar"]
    E -.-> D
    D -- Sim --> F[Enviar sinal para o Ar Condicionado]
    F --> G[Ar Condicionado responde que recebeu o sinal]
    G --> H[Registra no DynamoDB]
    H --> I[LED acende verde]
    I --> J["Define um timer de 30 minutos<br/>antes do Ar Condicionado desligar"]
    J --> K["Ar Condicionado está pronto<br/>para receber comandos via ESP32"]

    K --> L{Apertou o botão timer?}
    K --> M{Apertou o botão da temperatura?}
    K --> N{Apertou o botão de ligar/desligar?}

    %% Ramo do timer
    L -- Sim --> O{"Ainda está apertando?<br/>(segurando o botão)"}
    L -- Não --> K
    O -- Sim --> P["Diminui o timer para desligar<br/>o Ar Condicionado em 30min"]
    O -- Não --> Q["Aumenta o timer para desligar<br/>o Ar Condicionado em 30min"]
    P --> R["Registra no DynamoDB e no LCD"]
    Q --> R

    %% Ramo da temperatura
    M -- Não --> K
    M -- Sim --> S{"Ainda está apertando?<br/>(segurando o botão)"}
    S -- Sim --> T["Envia sinal para o Ar Condicionado<br/>para diminuir a temperatura"]
    S -- Não --> U["Envia sinal para o Ar Condicionado<br/>para aumentar a temperatura"]
    T --> R
    U --> R

    R --> J

    %% Ramo ligar/desligar
    N -- Não --> K
    N -- Sim --> V[Acende por um breve período o LED vermelho]
    V --> W["Desliga o Ar Condicionado, LCD e LEDS,<br/>mas mantém o ESP32 ligado"]
    W --> X([Fim])

    %% Estilos
    classDef decisao fill:#FFD93D,stroke:#333,color:#000;
    classDef processo fill:#4DA3FF,stroke:#333,color:#000;
    classDef terminal fill:#00C9A7,stroke:#333,color:#000;
    class D,L,M,N,O,S decisao;
    class B,C,E,F,G,H,I,J,K,P,Q,R,T,U,V,W processo;
    class A,X terminal;
## 8. Rastreabilidade
