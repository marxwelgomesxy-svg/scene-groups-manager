# Relatório de Testes — OBS Scene Groups Manager v1.0.0

## 1. Ambiente de execução

- **Sistema:** Linux `x86_64` (Debian 12)
- **Compilador disponível:** `g++ (Debian 12.2.0-14+deb12u1) 12.2.0`
- **Flags:** `-std=c++17 -Wall -Wextra -Wpedantic`
- **CMake / Qt 5.15.2 / MSVC / headers OBS 27.2.4:** **Não instalados** neste ambiente.

> **Transparência:** Os testes unitários do núcleo C++17 (`simple-json`, `scene-groups-manager`, `scene-tracker`, `multiview-controller`, `persistence` e `collection-manager` em modo sem `OSGM_WITH_OBS`) foram **compilados e executados realmente** neste ambiente. A compilação da DLL para Windows (`.dll`), o link contra `obs.lib`/`obs-frontend-api.lib` do OBS 27.2.4 e `Qt5::Core`/`Qt5::Widgets` (Qt 5.15.2), e os testes manuais dentro do OBS Studio 27.2.4 **ainda precisam ser executados** em uma máquina Windows usando `scripts\build-windows.ps1`.

## 2. Resultado real da suíte automatizada

Comando executado:

```bash
g++ -std=c++17 -Wall -Wextra -Wpedantic -IOBS-Scene-Groups-Manager/src -IOBS-Scene-Groups-Manager/tests \
  OBS-Scene-Groups-Manager/src/utils/simple-json.cpp \
  OBS-Scene-Groups-Manager/src/multiview-controller.cpp \
  OBS-Scene-Groups-Manager/src/scene-groups-manager.cpp \
  OBS-Scene-Groups-Manager/src/scene-tracker.cpp \
  OBS-Scene-Groups-Manager/src/persistence.cpp \
  OBS-Scene-Groups-Manager/src/collection-manager.cpp \
  OBS-Scene-Groups-Manager/tests/scene-groups-tests.cpp \
  OBS-Scene-Groups-Manager/tests/scene-tracker-tests.cpp \
  OBS-Scene-Groups-Manager/tests/multiview-tests.cpp \
  OBS-Scene-Groups-Manager/tests/persistence-tests.cpp \
  OBS-Scene-Groups-Manager/tests/test-main.cpp \
  -o /tmp/osgm_tests && /tmp/osgm_tests
```

Saída real (exit code `0`, 0 warnings):

```text
Running 23 OBS Scene Groups Manager unit tests...
[PASS] Test01_CreateGroup
[PASS] Test02_RenameGroup
[PASS] Test03_DeleteGroupPreservesScenes
[PASS] Test04_AddSingleAndMultipleScenes
[PASS] Test05_RemoveSingleAndMultipleScenes
[PASS] Test06_07_ActivateAndDeactivateGroup
[PASS] Test08_SceneInTwoGroups
[PASS] Test09_10_ConsumedSceneAndGroupReactivation
[PASS] Test11_ManualRestorePreservesProgramAndPreview
[PASS] Test20_SceneRenamePreservesLinksAndConsumption
[PASS] Test21_ManualSceneDeletionMarksMissingWithoutPurging
[PASS] Test23_EmptyGroupBehavior
[PASS] Test12_PreviewNeverConsumesScene
[PASS] Test13_14_ProgramAndCompletedTransitionConsumesOnlyPrevious
[PASS] Test15_InterruptedOrRevertedTransitionDoesNotConsume
[PASS] Test16_StudioModeEnabled
[PASS] Test17_StudioModeDisabled
[PASS] Test18_StartupAndShutdownNeverConsumeProgramScene
[PASS] Test22_ProgramSceneIsNeverHiddenInMultiview
[PASS] TestMultiviewFallbackHintWhenNativeRefreshUnavailable
[PASS] Test18_19_PersistenceRestartAndCollectionIsolation
[PASS] Test24_InvalidConfigIsPreservedAndDetected
[PASS] Test25_RecoverFromBackupWhenMainCorrupted
Summary: 23 passed, 0 failed.
```

## 3. Cobertura dos 25 cenários obrigatórios

| # | Cenário | Teste / Status |
| --- | --- | --- |
| 1 | Criar grupo | `Test01_CreateGroup` — PASS |
| 2 | Renomear grupo | `Test02_RenameGroup` — PASS |
| 3 | Excluir grupo sem excluir cena | `Test03_DeleteGroupPreservesScenes` — PASS |
| 4 | Adicionar uma/várias cenas | `Test04_AddSingleAndMultipleScenes` — PASS |
| 5 | Remover uma/várias cenas | `Test05_RemoveSingleAndMultipleScenes` — PASS |
| 6 | Ativar grupo | `Test06_07_ActivateAndDeactivateGroup` — PASS |
| 7 | Desativar grupo | `Test06_07_ActivateAndDeactivateGroup` — PASS |
| 8 | Cena em dois grupos | `Test08_SceneInTwoGroups` — PASS |
| 9 | Cena consumida | `Test09_10_ConsumedSceneAndGroupReactivation` — PASS |
| 10 | Reativação de grupo com cena consumida | `Test09_10_ConsumedSceneAndGroupReactivation` — PASS |
| 11 | Restauração manual | `Test11_ManualRestorePreservesProgramAndPreview` — PASS |
| 12 | Cena no Preview | `Test12_PreviewNeverConsumesScene` — PASS |
| 13 | Cena no Programa | `Test13_14_ProgramAndCompletedTransitionConsumesOnlyPrevious` — PASS |
| 14 | Transição concluída | `Test13_14_ProgramAndCompletedTransitionConsumesOnlyPrevious` — PASS |
| 15 | Transição interrompida | `Test15_InterruptedOrRevertedTransitionDoesNotConsume` — PASS |
| 16 | Studio Mode ativado | `Test16_StudioModeEnabled` — PASS |
| 17 | Studio Mode desativado | `Test17_StudioModeDisabled` — PASS |
| 18 | Reinicialização do OBS | `Test18_StartupAndShutdownNeverConsumeProgramScene` + `Test18_19_PersistenceRestartAndCollectionIsolation` — PASS |
| 19 | Troca de coleção | `Test18_19_PersistenceRestartAndCollectionIsolation` — PASS |
| 20 | Renomeação de cena | `Test20_SceneRenamePreservesLinksAndConsumption` — PASS |
| 21 | Exclusão manual de cena | `Test21_ManualSceneDeletionMarksMissingWithoutPurging` — PASS |
| 22 | Proteção da cena no Programa | `Test22_ProgramSceneIsNeverHiddenInMultiview` — PASS |
| 23 | Grupo vazio | `Test23_EmptyGroupBehavior` — PASS |
| 24 | Configuração inválida | `Test24_InvalidConfigIsPreservedAndDetected` — PASS |
| 25 | Recuperação de backup | `Test25_RecoverFromBackupWhenMainCorrupted` — PASS |

## 4. Checklist pendente em ambiente Windows com OBS Studio 27.2.4

- Compilar `obs-scene-groups-manager.dll` via `scripts\build-windows.ps1` (MSVC 2019 + Qt 5.15.2 + OBS 27.2.4).
- Validar dock acoplável/flutuante dentro do OBS 27.2.4.
- Validar atualização visual imediata da janela Multiview já aberta (ver limitação documentada em `docs/API-COMPATIBILITY.md`, seção 3.3).
- Validar transições Stinger, Corte, Esmaecer e T-bar parcial no Studio Mode em live de teste.
