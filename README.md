# ch — 참호전 C++ 3D 리메이크

[참호전(JS 웹판)](https://github.com/illeesam123/ubiquitous-chainsaw)을 자체 C++ 3D 엔진(CMake + SDL2 + OpenGL)으로 다시 만드는 프로젝트.
설계·이식 로드맵은 [docs/DESIGN.md](docs/DESIGN.md).

## 현재 단계: 1단계(헤드리스 코어) 완료 · 2단계(3D 뷰어) 시작
![screenshot](docs/screenshot.png)

| 모듈 | 내용 | JS 원본 |
|---|---|---|
| `src/core/rng.h` | hashStr · mulberry32 · 값 노이즈 | `core/core.js` |
| `src/sim/world` | 시드 기반 월드: 지형·언덕(층/경사)·나무·바위·마을·도로·철로·울타리·덤불·구덩이, 3D 높이 | `world/map.js`, `terrain-layers.js` |
| `src/sim/pathfind` | 8방향 A* (참호·물·덤불 비용) | `world/map.js findPath` |
| `src/sim/sim` | 병사 이동 · 소총 교전 · 그룹 이동 명령(링 배치) | `sim/units.js`, `combat.js` |
| `src/engine/*` | OpenGL 3.3 렌더러(지형 메시+벽, 인스턴스 프리미티브), 궤도 카메라, GL 로더 | `render/*` |
| `src/app/viewer.cpp` | SDL2 3D 뷰어: 선택·이동 명령·카메라 조작 | `ui/*` |

```
cmake -S . -B build && cmake --build build -j       # SDL2 가 있으면 chviewer 도 빌드
ctest --test-dir build --output-on-failure
./build/chviewer --seed alpha --size 96 --biome plain
./build/chsim_cli alpha 96 plain 12                 # 헤드리스 전투
```

### 뷰어 조작
좌클릭/드래그 = 선택(Shift 추가) · 우클릭 = 이동 명령 · WASD/방향키 = 카메라 이동 · 휠 = 확대 · 가운데 드래그/Q·E = 회전 · 스페이스 = 일시정지 · +/- = 배속 · R = 새 맵 · Esc = 종료.
헤드리스 확인: `xvfb-run ./build/chviewer --selftest`(입력·피킹), `--demo --frames N --shot out.ppm`(스크린샷).

### 골든 테스트
`tests/golden/terrain.txt`는 JS 게임에서 뽑은 값이다(`tools/gen_golden.js`): 난수열, 4개 시드 × 4개 바이옴 × 2개 크기 × (평지/언덕) = 64개 월드의 타일·장식·참호·도로·다리·덤불·층·경사·장애물 해시. 지형 코드를 바꾸면 JS 판과 어긋나는지 이 테스트가 잡아 준다.

## 아직 이식하지 않은 것 (정직한 현황)
- 지하(동굴)층, 자경단·진영 캠프, 특수 지형(요새·해안 등), 광석은 월드 생성에 없다. 골든은 이들을 끈 상태로 비교한다.
- 전투는 소총 교전만 있다(엄폐·건물·참호 보정, 차량, 폭격, AI, 자원·상점 없음). 뷰어의 적 병사는 임시로 "가까운 아군에게 다가가기"만 한다.
- 렌더링은 프로시저럴 저폴리 프리미티브(상자·원뿔·구)이고 그림자·텍스처·애니메이션·체력바·UI 텍스트가 없다.
- 이 개발 환경에서는 소프트웨어 GL(llvmpipe)로만 확인했다. 실제 GPU 성능·60fps 여부는 측정하지 못했다.
