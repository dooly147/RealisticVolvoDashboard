# Realistic Volvo Dashboard (plugin) &emsp; [DOWNLOAD ➜](https://github.com/dooly147/RealisticVolvoDashboard/releases/latest/download/RealisticVolvoDashboard.dll)

[한국어 설명](#한국어)

The plugin for the Euro Truck Simulator 2 mod **Realistic Volvo Dashboard**, a dashboard for the Volvo FH Series 6 (2024). It gives the dashboard what the game does not show by itself: axle weights, the windows on both sides, warnings, emergency braking, the way to the next waypoint, the following distance, lane keeping and the settings window.

You need both: the mod from the Steam Workshop and this plugin.

## Install

1. Close the game.
2. Download [`RealisticVolvoDashboard.dll`](https://github.com/dooly147/RealisticVolvoDashboard/releases/latest/download/RealisticVolvoDashboard.dll).
3. Put it in `Steam\steamapps\common\Euro Truck Simulator 2\bin\win_x64\plugins`. If there is no `plugins` folder, make one.
4. Turn on the mod in the Mod Manager.
5. Start the game and press **OK** when it asks about SDK features.

To remove it, close the game and delete the file. If you still have `VolvoDash.dll` (an early test version), delete it.

## Keys

| Key | What it does |
| --- | --- |
| `Shift + F11` | Open and close the settings |
| `[` | Next window on the left |
| `]` | Next window on the right |

All keys can be changed in the settings window.

## Windows

| Right window | What it shows |
| --- | --- |
| Brake air pressure | The pressure and the safe range |
| Oil, coolant, turbo | One window each |
| Destination and rest | Arrival time (at the destination or the next waypoint), time until you need sleep, time until the mandatory break |
| Weights | Everything together, and the cargo |
| Damage and wear | Truck, trailer and cargo: damage (wrench), permanent wear (arrow), tyres (wheel) |
| Delivery | City, cargo, and the time left. Amber: less than an hour to spare. Red: you would be late |

The left window shows consumption and range, or only the average consumption.

The small window at the lower right shows the ETA, the distance and the time. It follows the navigation of the game: a flag is the destination, a pin is the next waypoint.

## Suspension height

The axle page shows in green how far the front, the rear and the trailer stand above (+) or below (-) their usual height, in millimetres. At the usual height nothing is shown.

## Emergency braking

When the emergency braking of the game stops your truck, a red warning appears on every page. The plugin only shows it. Whether the truck brakes is up to the game, so turn it on in the game options if you want it.

## Settings window

`Shift + F11` opens it. There you can:

- choose what the left and right windows show;
- choose the lowest speed for cruise control (30, 25, 20 or 15 km/h) and what happens if you set it lower: it turns off or stays there;
- choose the lowest speed for lane keeping (55, 50, 40 or 30 km/h);
- change the keys;
- turn the note about new versions on or off.

It uses the display language of your Windows (16 languages).

The plugin only lowers the speed from which cruise control and lane keeping can be used, and only while you drive a Volvo. Everything else works as in the original game. If your speed drops below the lowest speed with cruise control on, please brake yourself: the game may switch it off and release the brakes.

It can be used together with Realistic Scania Smart Dash. Each truck keeps its own settings.

## Good to know

- For left-hand and right-hand drive cabs. The units follow the game's settings (miles, mpg, °F, psi, pounds, tons). In right-hand drive cabs the dial and the speed are always in mph.
- It may not work with other Volvo mods or dashboard mods. Just try it.
- Made for single player. It can also be used in Convoy if the host turns on optional mods, but I have not tested that yet. Feedback is welcome.
- It works in the memory of the running game and changes no game files. After a game update some parts may stop working.
- While the game is in front it listens for its own keys, and while the settings window is open it keeps the mouse and keyboard from the game.
- When the game starts it asks GitHub once for the number of the newest version. If there is a newer one, a small note stays on the first screen until you start to load your game. Nothing is downloaded by itself. You can turn this off in the settings (**Tell me about new versions**), and then it does not go online at all.
- Your choices are saved in `RealisticVolvoDashboard.ini` beside the plugin.
- If something does not work, look for lines with `[Volvo dash]` in `Documents\Euro Truck Simulator 2\game.log.txt`.

## Build

You need Zig (or another C++17 compiler for Windows) and the headers of the SCS Telemetry SDK.

```
zig c++ -target x86_64-windows-gnu -std=c++17 -I<scs-sdk>/include -I<scs-sdk>/include/common -O2 -shared -s -o RealisticVolvoDashboard.dll source/VolvoDash.cpp -lgdiplus -lgdi32 -luser32 -lwinhttp -lshell32 -lole32
```

---

## Donate

[![Donate](https://img.shields.io/badge/Donate-PayPal-0070BA?style=for-the-badge&logo=paypal&logoColor=white)](https://www.paypal.com/ncp/payment/5RLNZRNZ3BE3W)

The mod and plugin are free. Donations are optional.

# 한국어

유로 트럭 시뮬레이터 2 모드 **Realistic Volvo Dashboard**의 플러그인입니다. 볼보 FH 시리즈 6 (2024) 계기판에 게임이 원래 보여 주지 않는 것을 보여 줍니다: 축별 무게, 양쪽 창, 경고 알림, 긴급제동, 다음 경유지까지의 길, 차간 거리, 차선 유지, 설정창.

스팀 창작마당의 모드와 이 플러그인이 둘 다 필요합니다.

## 설치

1. 게임을 끕니다.
2. [`RealisticVolvoDashboard.dll`](https://github.com/dooly147/RealisticVolvoDashboard/releases/latest/download/RealisticVolvoDashboard.dll)을 받습니다.
3. `Steam\steamapps\common\Euro Truck Simulator 2\bin\win_x64\plugins`에 넣습니다. `plugins` 폴더가 없으면 새로 만드세요.
4. 모드 관리자에서 모드를 켭니다.
5. 게임을 켜고, SDK 기능을 쓰겠냐고 물으면 **확인**을 누릅니다.

지우려면 게임을 끄고 파일을 삭제하면 됩니다. 예전 시험판인 `VolvoDash.dll`이 있으면 지워 주세요.

## 키

| 키 | 기능 |
| --- | --- |
| `Shift + F11` | 설정창 열기, 닫기 |
| `[` | 왼쪽 창 바꾸기 |
| `]` | 오른쪽 창 바꾸기 |

모든 키는 설정창에서 바꿀 수 있습니다.

## 창

| 오른쪽 창 | 내용 |
| --- | --- |
| 브레이크 공기압 | 현재 압력과 안전 범위 |
| 엔진오일, 냉각수, 터보 | 각각 한 창씩 |
| 목적지와 휴식 | 도착 시각(목적지 또는 다음 경유지), 잠을 자야 할 때까지 남은 시간, 의무 휴식까지 남은 시간 |
| 무게 | 전체 무게와 짐 무게 |
| 손상과 마모 | 트럭, 트레일러, 짐: 대미지(렌치), 영구 마모(화살표), 타이어(바퀴) |
| 운송 정보 | 도착지, 화물, 남은 시간. 주황색은 여유가 한 시간 미만, 빨간색은 늦는다는 뜻입니다 |

왼쪽 창은 연비와 주행 가능 거리를 보여 주고, 평균 연비만 띄울 수도 있습니다.

오른쪽 아래 작은 창에는 ETA와 거리, 시간이 나옵니다. 게임 내비를 따라가며, 깃발은 목적지, 핀은 다음 경유지입니다.

## 서스펜션 높이

축하중 화면에 앞축, 뒷축, 트레일러가 기본 높이보다 얼마나 높거나(+) 낮은지(-) 초록색 mm로 나옵니다. 기본 높이일 때는 나오지 않습니다.

## 긴급제동

게임의 긴급제동이 걸리면 어느 화면에서든 빨간 경고가 뜹니다. 플러그인은 표시만 합니다. 제동은 게임이 하는 것이니, 쓰시려면 게임 옵션에서 켜 주세요.

## 설정창

`Shift + F11`로 엽니다. 설정창에서는 다음을 할 수 있습니다.

- 왼쪽 창과 오른쪽 창에 띄울 내용 고르기
- 크루즈 최저 속도 고르기 (30, 25, 20, 15km/h), 더 내리면 꺼질지 유지할지 고르기
- 차선 유지 최저 속도 고르기 (55, 50, 40, 30km/h)
- 키 바꾸기
- 새 버전 알림 켜기와 끄기

윈도우 표시 언어에 맞춰 나옵니다. (16개 언어)

플러그인은 볼보를 몰 때만, 크루즈와 차선 유지를 쓸 수 있는 최저 속도만 낮춥니다. 나머지는 모두 게임 순정 그대로입니다. 크루즈를 켠 채 최저 속도 아래로 떨어지면 직접 브레이크를 밟아 주세요. 게임이 크루즈를 끄면서 브레이크도 놓을 수 있습니다.

Realistic Scania Smart Dash와 같이 쓸 수 있습니다. 설정은 트럭마다 따로 적용됩니다.

## 알아 두세요

- 좌핸들과 우핸들 모두 됩니다. 단위가 게임 설정을 따릅니다. (마일, mpg, °F, psi, 파운드, 톤) 우핸들은 원형 눈금과 현재 속도가 항상 mph입니다.
- 다른 볼보 모드나 계기판 모드와 함께 쓰면 안 될 수 있습니다. 직접 시험해 보세요.
- 싱글플레이용입니다. 방장이 "선택형 MOD 사용"을 켜면 콘보이에서도 쓸 수 있지만, 아직 시험해 보지 못해서 피드백이 필요합니다.
- 실행 중인 게임의 메모리에서 작동하며 게임 파일은 바꾸지 않습니다. 게임이 업데이트되면 일부 기능이 멈출 수 있습니다.
- 게임이 앞에 있는 동안 자기 키를 기다립니다. 설정창이 열려 있는 동안에는 마우스와 키보드 입력이 게임으로 가지 않습니다.
- 게임을 켤 때 GitHub에서 최신 버전 번호를 한 번 확인합니다. 새 버전이 있으면 첫 화면에 작은 알림이 뜨고, 게임을 불러오면 사라집니다. 파일을 자동으로 받지는 않습니다. 설정창에서 새 버전 알림을 끄면 인터넷에 접속하지 않습니다.
- 설정은 플러그인 옆의 `RealisticVolvoDashboard.ini`에 저장됩니다.
- 문제가 있으면 `Documents\Euro Truck Simulator 2\game.log.txt`에서 `[Volvo dash]`가 들어간 줄을 확인하세요.
