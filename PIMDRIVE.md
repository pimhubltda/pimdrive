# PIMDrive

O PIMDrive é o app de computador do [PIMHub](https://pimhub.app.br) para as pastas dos processos no Windows. Ele usa o
código aberto do [app de computador do Nextcloud](https://github.com/nextcloud/desktop) (licença GPL versão 2) e não é
produto da Nextcloud GmbH.

- **Ramo `pimdrive`:** o código com a marca do PIMDrive. O ramo `master` acompanha o original do Nextcloud.
- **A marca:** `NEXTCLOUD.cmake` (nome, empresa, servidor fixo `https://pimhub.app.br`, identificadores próprios),
  `theme/colored/PIMDrive-icon.svg`, `theme/colored/wizard_logo.*`, `theme/pimdrive.VisualElementsManifest.xml`,
  as imagens do instalador em `admin/win/msi/gui/` e o aviso na tela Sobre (`src/libsync/theme.cpp`).
- **O ícone da bandeja:** o logo do PIMHub com o selo do estado no canto (sincronizado, sincronizando, atenção, erro,
  pausado, desconectado), como o do Microsoft Defender (pedido de 20/12/2026). Os arquivos `theme/{colored,white,black}/state-*.svg`
  saem de `admin/win/pimdrive/icones_da_bandeja.py` (`python3 admin/win/pimdrive/icones_da_bandeja.py`, com o shapely);
  o selo fica separado do logo por um vão transparente, que aparece bem na barra clara e na escura. `white` e `black`
  são os da opção de ícones monocromáticos.
- **O painel ao lado do relógio** (pedido de 23/12/2026, a opção A): um clique no ícone abre o estado, os últimos
  50 arquivos (uns seis de cada vez, com a rolagem: "o OneDrive mostra uma lista extensa", 23/12/2026) e os botões Abrir pasta, Abrir o Hub, Lixeira (a pasta, no Explorador; antes da primeira sincronização, a página do site), Pausar e Ajustes; dois cliques abrem a pasta; o botão direito, o menu de
  sempre. O nome do arquivo abre o arquivo, e o nome do cliente, a pasta dele. No Windows, entra no lugar do menu do
  Nextcloud. `src/gui/tray/traypanel.*` só desenha, `traypanelcontroller.*` liga ao programa e `recentfiles.*` guarda a
  lista em `arquivos-recentes.json`, na pasta dos dados (o que falta para os 50 vem do registro da sincronização). As
  exclusões aparecem também; as feitas juntas no mesmo cliente ficam numa linha só ("69 arquivos").
- **O que some da pasta não some do Hub sem perguntar** (23/12/2026: a versão nova abriu com a pasta vazia e o registro
  da sincronização cheio, e o sincronizador apagou do Hub 99 arquivos). Se nada do que o registro conhece existe no
  computador, a pasta é preenchida de novo a partir do Hub (`SyncEngine::localFolderWasEmptied`). Se somem mais de 20
  arquivos (mais de 3 na primeira sincronização depois de abrir), o PIMDrive pergunta antes de apagar do Hub, qualquer
  que seja a opção `promptDeleteAllFiles`; "Trazer de volta" devolve só os que sumiram. Os limites ficam em
  `src/gui/folder.cpp`.
- **Os arquivos que voltam, cada um na sua pasta** (23/12/2026: cinco arquivos de uma cliente apareceram por segundos na
  pasta de outro): o Windows cria de uma vez os marcadores de uma pasta só, e o Nextcloud juntava os de várias pastas
  quando elas não tinham mudado no servidor. Agora há um trabalho por pasta (`BulkPropagatorDownloadJob::accepts`). E a
  pasta em que algo mudou é marcada como sincronizada no fim (`OwncloudPropagator::markChangedFoldersInSync`): antes, o
  Explorador a mostrava com as setas até a próxima conferência completa, de hora em hora.
- **As pastas que o Windows desligou do PIMDrive** (23/12/2026: quase todas as pastas dos clientes com as setas azuis,
  com tudo sincronizado): ao desinstalar o pacote, o Windows transforma em comuns as pastas e os arquivos que ficam no
  computador. A versão nova só religava as que mudavam, e para o Explorador basta uma pasta comum, ou marcada como não
  sincronizada, para todas as de cima ficarem com as setas. Agora a conferência completa (ao abrir e de hora em hora)
  religa todas (`Vfs::isFolderInSync`, em `ProcessDirectoryJob::processFileFinalize`), também as que estão só na nuvem.
- **Os arquivos do processo só na nuvem no painel** (23/12/2026: os documentos do PIMTransfer não apareciam; "o OneDrive
  só mostra arquivos no painel e não pastas"): dessas pastas, o sincronizador sabe que algo mudou, mas não olha dentro.
  O painel pergunta ao Hub quais arquivos chegaram (`src/gui/tray/onlinefoldernews.*`: um PROPFIND da pasta que mudou,
  uns segundos depois da última mudança, com o `nc:upload_time`, do Hub v1134 em diante). O programa nunca consulta esses
  arquivos no disco (`RecentFile::isInOnlineFolder`): o Windows ficaria esperando por ele mesmo.
- **A Lixeira no Explorador** (23/12/2026: "a lixeira deve ser acessada pelo explorador e ser capaz de fazer a
  restauração e exclusão"; no lugar do atalho da 1.0.19, que sai sozinho): a pasta `Lixeira` do Hub (v1137 em diante),
  sempre só na nuvem. A sincronização nunca apaga nada dela: o Hub recusa, e o que some da pasta volta. Só um pedido da
  pessoa, com a confirmação, apaga de vez (`src/gui/trashfolder.*`; a pergunta fica em `trashquestion.*`): o botão direito
  (Restaurar e Excluir de vez) ou a tecla Delete. O arquivo que some da pasta com o programa aberto só gera a pergunta se
  foi apagado: pelo número do arquivo no disco, o programa sabe se ele foi arrastado para outro lugar. Até a resposta, a
  sincronização espera; se outra mudança a fizer rodar antes, o arquivo volta e a pergunta continua (na 1.0.21 e na 1.0.22,
  a sincronização de menos de meio segundo o trazia antes da pergunta, que não aparecia). O que sai da pasta porque foi
  excluído de vez no site não gera pergunta. Arrastar para fora restaura onde a pessoa soltou; arrastar para dentro exclui.
- **O que se arrasta do computador para o PIMDrive é copiado** (23/12/2026: "faça eles irem como cópia e não enviar o
  arquivo original"); entre as pastas do PIMDrive, continua movendo, e com o Shift a pessoa move. O Explorador pergunta à
  `PIMDriveExplorer.dll` (`src/libsync/vfs/cfapi/explorerext`), que ele carrega dentro dele: por isso, só a API do Windows,
  sem o Qt. É a mesma biblioteca dos dois comandos da Lixeira. As três classes são registradas pelo `AppxManifest.xml` do
  pacote; no MSI, fora do pacote, elas não aparecem. O arrastar precisa do Windows 11 (no 10, continua movendo).
- **O arquivo solto numa pasta que está só na nuvem** (23/12/2026): o sincronizador não olha dentro dela. O arquivo ficava
  parado ali e, se foi movido, contava como apagado onde estava. Agora, antes de sincronizar, o programa abre a pasta
  (`src/gui/onlinefolderopener.*`): quem pede ao Windows é outro processo, porque o próprio programa é quem responde.
- **O tempo até o Hub** (23/12/2026: "Quero que o PIMDrive seja rápido na sincronização igual ao OneDrive"): o que muda no
  computador chega ao Hub em até 2 segundos, e o que muda no site chega ao computador em cerca de meio segundo. O programa
  esperava de 10 a 16 segundos depois de uma exclusão: no Windows, a primeira passada para no meio para conferir se o arquivo
  não foi só movido, e a segunda só vinha no próximo ciclo. Agora ela vem em 0,6 segundo. Todos os tempos ficam num lugar só,
  `src/gui/syncdelay.h`, com os testes em `test/testfolderman.cpp` e `test/testsynccfapi.cpp`.
- **Os testes:** `.github/workflows/pimdrive-testes.yml` compila no Linux e roda os testes do motor da sincronização e do
  painel a cada envio ao ramo `pimdrive`; `pimdrive-testes-windows.yml` roda no Windows os dos arquivos sob demanda.
- **A montagem:** `.github/workflows/pimdrive-windows.yml` monta o instalador MSI com os roteiros do próprio Nextcloud
  (`admin/win/scripts`) a cada envio ao ramo `pimdrive` e publica o MSI como versão de teste. O registro de cada
  montagem fica no ramo `registros`.

## Pacote MSIX e nome

- **O nome que a pessoa vê:** "PIMDrive", no menu Iniciar, na Microsoft Store e na pasta do Explorador (pedido de
  12/12/2026; `APPLICATION_NAME` em `NEXTCLOUD.cmake` e na montagem, a pasta padrão em `Theme::defaultClientFolder`:
  `C:\Users\<usuário>\PIMDrive`; os dados em `AppData\Roaming\PIMDrive`). De 08 a 12/12/2026 foi "PIMHub" e, antes,
  "Drive do PIMHub": quem tinha um teste daquela época conecta de novo.
- **Dentro do pacote MSIX** (o da Microsoft Store, só com o PIMDrive, montado no repositório
  pimhubltda/pimhub-windows a partir deste MSI): o Windows guarda só
  para o pacote o que o app grava no registro, então as chaves do SyncRootManager que o Nextcloud grava direto não
  chegam ao Explorador. No pacote, `cfapiwrapper.cpp` registra a pasta pela API oficial
  (`StorageProviderSyncRootManager`): o Windows põe a pasta na lateral do Explorador; os manipuladores do Explorador
  (estado e miniaturas) vêm declarados no `AppxManifest.xml` do pacote. Fora do pacote (o MSI), nada muda.
