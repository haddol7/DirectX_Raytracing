# Arpeggi

![Step5 최종 DXR 렌더링 — 초원 위의 집과 구름](images/step5-clouds.jpg)

*Step5 최종 렌더링 — 2560 × 1440, 512 SPP. 원본 장면은 Toby Noby의 [The House on the Hill](https://www.blendkit.com/asset-gallery-detail/d9e6e67f-9896-4eaa-a151-38e021845f73/).*

Direct3D 12와 DXR로 구현한 GPU 경로 추적 렌더러. Cornell Box의 직접광부터 구름 내부의 다중 산란까지 구현하고, 표면 렌더링 결과를 Mitsuba와 비교했다.

| 프로젝트 | 구현 내용 |
|---|---|
| [Step0](Step0/) | 표면 교차, 기하 법선, 거울 반사 |
| [Step1](Step1/) | 확산 BSDF 샘플링과 직접광 누적 |
| [Step2](Step2/) | 광원 샘플링(NEE), 직접광 MIS, Kahan 누적 보정 |
| [Step3](Step3/) | 경로 깊이에 따른 다중 반사와 간접광 |
| [Step4](Step4/) | 메시 인스턴싱, 텍스처, 알파 컷아웃, 거친 금속 재질과 환경광 |
| [Step5](Step5/) | 밀도 격자를 이용한 구름의 투과와 다중 산란 |

## 실행 예제

| 장면 | DXR 렌더 결과 |
|---|---|
| **Veach MIS**<br>Step4에서 구형 광원과 금속 반사판을 코드로 생성한다.<br>960 × 540, 4,096 SPP, 최대 깊이 3 | <img src="images/step4-veach.png" alt="크기가 다른 구형 광원과 거칠기가 다른 금속 반사판의 하이라이트" width="480"> |

1. Visual Studio 2022에서 [Arpeggi.sln](Arpeggi.sln)을 열고 **Release / x64**를 선택한다. DXR 지원 GPU, C++ 도구 집합 v143, Windows SDK 10.0.19041.0을 사용했다.
2. **Step4**를 시작 프로젝트로 지정한다. **Step4 속성 → 디버깅**에서 작업 디렉터리를 `$(ProjectDir)`로 설정한다.
3. 명령 인수에 `-scene veach-mis -width 960 -height 540 -spp 4096 -depth 3 -seed 0 -vsync 0`을 넣고 **F5**로 실행한다.

Step0~3의 Cornell Box 입력은 저장소에 포함돼 있다. Step4의 기본 초원 장면과 Step5의 구름 장면은 별도로 관리하는 장면 패키지가 필요하다. 위 Veach 예제는 추가 다운로드 없이 실행할 수 있다.

## 출처

- [DXR 기반 코드](https://github.com/acmarrs/IntroToDXR) / [Mitsuba 실습 코드](https://github.com/shinyoung-yi/lecture-rendering-mitsuba)
- [Veach MIS 장면 — Benedikt Bitterli, CC0](https://benedikt-bitterli.me/resources/) / [DXR 장면 생성 코드](Step4/src/VeachScene.cpp)
- [Cornell Box 출처와 변환 내역](CORNELL_SOURCE.md) / [기타 장면 및 텍스처 라이선스](LICENSES.txt)
