# Guia de Compilação, Instalação, Remoção e Depuração (Windows)

## 1. Requisitos do ambiente de compilação

- Windows 10 ou Windows 11 (64 bits recomendado).
- Visual Studio 2019 (workload *Desktop development with C++*).
- Windows 10 SDK (`10.0.19041.0` ou superior).
- CMake >= 3.16.
- Qt **5.15.2** MSVC 2019 64-bit (`C:\Qt\5.15.2\msvc2019_64`).
- Código-fonte e build do **OBS Studio 27.2.4** (`https://github.com/obsproject/obs-studio/tree/27.2.4`).

> **Importante:** OBS Studio 27.2.4 utiliza **Qt 5.15.2**. Não utilize Qt 6 para compilar este plugin para a versão 27.2.4.

## 2. Compilação automática da DLL via GitHub Actions (sem instalar VS/Qt localmente)

O projeto já inclui `.github/workflows/build-windows.yml`. Basta enviar a pasta `OBS-Scene-Groups-Manager/` para um repositório no GitHub e executar o workflow **Build Windows Plugin (OBS 27.2.4)** na aba **Actions**. Ao concluir, baixe o artefato `obs-scene-groups-manager-1.0.0-win-x64.zip` com a DLL pronta (`obs-scene-groups-manager.dll`).

## 3. Compilação local da DLL e testes no Windows

Execute no PowerShell:

```powershell
.\scripts\build-windows.ps1 `
    -ObsSourceDir "C:\src\obs-studio" `
    -ObsBuildDir "C:\src\obs-studio\build" `
    -Qt5Dir "C:\Qt\5.15.2\msvc2019_64" `
    -Config Release `
    -Arch x64
```

Para gerar o pacote ZIP pronto para distribuição:

```powershell
.\scripts\package-windows.ps1 -Config Release -Arch x64
```

## 3. Estrutura final de instalação no OBS Studio 27.2.4

```text
C:\Program Files\obs-studio\
├── obs-plugins\
│   └── 64bit\
│       └── obs-scene-groups-manager.dll
└── data\
    └── obs-plugins\
        └── obs-scene-groups-manager\
            └── locale\
                ├── pt-BR.ini
                └── en-US.ini
```

Instalação automática (PowerShell como Administrador, se estiver em `Program Files`):

```powershell
.\scripts\install-windows.ps1 -ObsInstallDir "C:\Program Files\obs-studio"
```

Depois, abra o OBS Studio 27.2.4 e habilite **Painéis (Docks) → SCENE GROUPS MANAGER**.

## 4. Remoção

```powershell
.\scripts\uninstall-windows.ps1 -ObsInstallDir "C:\Program Files\obs-studio"
```

Adicione `-RemoveUserConfig` somente se quiser apagar também `%APPDATA%\obs-studio\plugin_config\obs-scene-groups-manager`.

## 5. Depuração

- Para depuração no Visual Studio, compile com `-Config Debug`.
- Anexe o depurador ao processo `obs64.exe` e defina breakpoints em `PluginController::HandleFrontendEvent` ou `MultiviewController::ApplyBatch`.
- Logs e backups de configuração ficam em `%APPDATA%\obs-studio\plugin_config\obs-scene-groups-manager\`.
- Se o arquivo `config.json` ficar inválido, ele **não** é apagado: o plugin preserva uma cópia `config.json.corrupt.<timestamp>` e tenta recuperar automaticamente de `config.json.bak`.
