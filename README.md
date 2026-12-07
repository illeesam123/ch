# ch — 참호전 C++ 3D 리메이크

[참호전(JS 웹판)](https://github.com/illeesam123/ubiquitous-chainsaw)을 자체 C++ 3D 엔진(CMake + SDL2 + OpenGL)으로 다시 만드는 프로젝트.
설계·이식 로드맵은 [docs/DESIGN.md](docs/DESIGN.md).

## 현재 단계: 1단계 — 헤드리스 시뮬레이션 코어
창·그래픽 없이 도는 `chsim` 라이브러리. JS 원본과 **같은 시드면 같은 지형**을 만든다(골든 테스트로 검증).

| 모듈 | 내용 | JS 원본 |
|---|---|---|
| `src/core/rng.h` | hashStr · mulberry32 · 값 노이즈 | `core/core.js` |
| `src/sim/world` | 시드 기반 지형(평원/습지/설원/황무지), 이동 배율 | `world/map.js` |
| `src/sim/pathfind` | 8방향 A* (참호·물·덤불 비용) | `world/map.js findPath` |
| `src/sim/sim` | 병사 이동 · 소총 교전 · 결정론적 스텝 | `sim/units.js`, `combat.js` |

```
cmake -S . -B build && cmake --build build -j
ctest --test-dir build --output-on-failure
./build/chsim_cli alpha 96 plain 12     # 시드, 크기, 바이옴, 팀당 병사수
```

### 골든 테스트
`tests/golden/terrain.txt`는 JS 게임에서 뽑은 값이다(난수열, 4개 시드 × 4개 바이옴 × 2개 크기의 지형 해시). 지형·난수 코드를 바꿨다면 JS 판과 어긋나지 않는지 이 테스트가 잡아 준다.

## 아직 이식하지 않은 것 (정직한 현황)
- 지형 생성은 **평지 모드**(언덕·강·마을·나무·바위 배치 제외)다. 난수 소비 순서가 언덕부터 달라지므로, 이후 단계에서 순서대로 이식하며 골든을 확장한다.
- 전투는 소총 교전만 있다(엄폐·건물·참호 보정, 차량, 폭격, AI 없음).
- 3D 렌더링·입력·UI·오디오는 2단계 이후.
