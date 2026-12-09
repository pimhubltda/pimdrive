# PIMDrive

O PIMDrive é o app de computador do [PIMHub](https://pimhub.app.br) para as pastas dos processos no Windows. Ele usa o
código aberto do [app de computador do Nextcloud](https://github.com/nextcloud/desktop) (licença GPL versão 2) e não é
produto da Nextcloud GmbH.

- **Ramo `pimdrive`:** o código com a marca do PIMDrive. O ramo `master` acompanha o original do Nextcloud.
- **A marca:** `NEXTCLOUD.cmake` (nome, empresa, servidor fixo `https://pimhub.app.br`, identificadores próprios),
  `theme/colored/PIMDrive-icon.svg`, `theme/colored/wizard_logo.*`, `theme/pimdrive.VisualElementsManifest.xml`,
  as imagens do instalador em `admin/win/msi/gui/` e o aviso na tela Sobre (`src/libsync/theme.cpp`).
- **A montagem:** `.github/workflows/pimdrive-windows.yml` monta o instalador MSI com os roteiros do próprio Nextcloud
  (`admin/win/scripts`) a cada envio ao ramo `pimdrive` e publica o MSI como versão de teste. O registro de cada
  montagem fica no ramo `registros`.

## Pacote MSIX e nome (08/12/2026)

- **O nome que a pessoa vê:** "PIMHub", o mesmo do app (`APPLICATION_NAME` em `NEXTCLOUD.cmake`, a pasta padrão em
  `Theme::defaultClientFolder`: `C:\Users\<usuário>\PIMHub`; pedido de 08/12/2026: "É possível colocar como PIMHub? O
  mesmo nome do app" › "Faça"; até e442f04, "Drive do PIMHub"). Os dados ficam em `AppData\Roaming\PIMHub`, longe dos
  do app (`AppData\Local\PIMHub`). O nome curto, o executável e as pastas internas continuam `PIMDrive`/`pimdrive`.
- **Dentro do pacote MSIX** (o app PIMHub para Windows, repositório pimhubltda/pimhub-windows): o Windows guarda só
  para o pacote o que o app grava no registro, então as chaves do SyncRootManager que o Nextcloud grava direto não
  chegam ao Explorador. No pacote, `cfapiwrapper.cpp` registra a pasta pela API oficial
  (`StorageProviderSyncRootManager`): o Windows põe a pasta na lateral do Explorador; os manipuladores do Explorador
  (estado e miniaturas) vêm declarados no `AppxManifest.xml` do pacote. Fora do pacote (o MSI), nada muda.
