# Tidy UI for the Canon 5D Mark III

[한국어 설명](#한국어)

A cleaner look for Magic Lantern on the 5D Mark III: the settings menu, the information
bars, and everything that is drawn over the live image. The features and the button
controls are the same as in the original.

> **First camera test done (December 2026).** On a real 5D Mark III with firmware 1.2.3 it
> starts from an SD card and the new screens show correctly. Recording and long use are not
> tested yet, and for firmware 1.1.3 it was only compiled. There is no download here. If you
> build it and try it, you do so at your own risk.

The pictures below are not photos of a camera. They were made on a computer with the real
drawing code; the landscape and all the values are examples.

## Settings menu

| Original | Tidy UI |
|---|---|
| ![Original menu](menu-before.png) | ![Tidy menu](menu-after.png) |
| ![Original submenu](submenu-before.png) | ![Tidy submenu](submenu-after.png) |
| ![Original list of choices](choices-before.png) | ![Tidy list of choices](choices-after.png) |

- Values are aligned to the right, and ON/OFF items have a switch.
- One accent color shows what is selected and what is enabled.
- Submenus use the whole screen and show where you are.

## Shooting screen

| Original | Tidy UI |
|---|---|
| ![Original movie screen](live-before.png) | ![Tidy movie screen](live-after.png) |
| ![Original photo screen](photo-before.png) | ![Tidy photo screen](photo-after.png) |

- Every item has its own place, so nothing jumps around when a value changes.
- Exposure settings are large and white; the rest is small and gray.

## Changing a setting over the live image

| Original | Tidy UI |
|---|---|
| ![Original setting line](setting-before.png) | ![Tidy setting line](setting-after.png) |

There is no background behind the text, only a thin outline, so it hides very little of
the image.

## More screens

| Recording, with waveform and clipping warning | RAW histogram, spotmeter and audio meters |
|---|---|
| ![Recording](recording-after.png) | ![Shooting aids](aids-after.png) |

| Notification | File manager |
|---|---|
| ![Notification](notification-after.png) | ![File manager](files-after.png) |

## Turning parts of it off

Each part has its own switch in `platform/5D3.123/features.h` (and `platform/5D3.113/features.h`).
Remove the line and rebuild to get the original look back:

| Switch | What it changes |
|---|---|
| `FEATURE_TIDY_MENU` | settings menu |
| `FEATURE_TIDY_LV_MENU` | setting line over the live image |
| `FEATURE_TIDY_LVINFO` | information bars (movie mode) |
| `FEATURE_TIDY_PHOTO_BARS` | information bars (photo mode); needs `FEATURE_TIDY_LVINFO` |
| `FEATURE_TIDY_GRAPHS` | histogram, waveform, spotmeter, audio meters |
| `FEATURE_TIDY_NOTIFY` | notifications |
| `FEATURE_TIDY_FILE_MAN` | file manager; needs `FEATURE_TIDY_MENU` |

Based on [magiclantern_simplified](https://github.com/reticulatedpines/magiclantern_simplified)
(June 2025). This is a personal project and not an official Magic Lantern release.
The code was written with the help of AI (Claude).

---

## 한국어

캐논 5D Mark III용 매직랜턴의 화면을 깔끔하게 정돈한 버전이에요. 설정 메뉴, 촬영 정보 줄,
촬영 화면 위에 그려지는 표시를 바꿨고, 기능과 버튼 조작은 원본과 같아요.

> **실제 카메라에서 처음으로 확인했어요(2026년 12월).** 펌웨어 1.2.3인 5D Mark III에서 SD카드로
> 켜지고, 새 화면이 잘 나와요. 녹화와 오래 쓰는 시험은 아직 하지 않았고, 펌웨어 1.1.3은 빌드만
> 확인했어요. 설치 파일은 제공하지 않아요. 직접 빌드해서 쓸 때 생기는 문제는 본인 책임이에요.

위의 그림은 카메라를 찍은 사진이 아니라, 실제 화면 그리기 코드를 컴퓨터에서 실행해 만든
것이에요. 풍경과 숫자는 예시예요.

- **설정 메뉴:** 값을 오른쪽에 맞추고, 켜고 끄는 항목은 스위치로 보여줘요.
- **촬영 화면:** 항목마다 자리가 정해져 있어서 값이 바뀌어도 움직이지 않아요.
- **촬영 중 설정 바꾸기:** 배경 없이 테두리 있는 글자만 보여서 영상을 거의 가리지 않아요.
- **그 밖에:** 히스토그램, 파형, 측정점, 소리 막대, 알림, 파일 관리자도 같은 모양으로 맞췄어요.

부분마다 `features.h`의 `FEATURE_TIDY_*` 줄을 지우고 다시 빌드하면 원래 모양으로 돌아가요.
개인이 만든 것이고, 매직랜턴 공식 버전이 아니에요. 코드는 AI(Claude)의 도움을 받아 만들었어요.
