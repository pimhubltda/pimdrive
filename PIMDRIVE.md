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
