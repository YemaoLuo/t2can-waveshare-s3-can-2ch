> ⚠️ **仅供研究与学习**
>
> 这个固件会直接往特斯拉的 CAN 总线上发报文，不是方向盘上的物理操作。只适合在台架、代码审查和受控环境里使用。
>
> **不要在公路上使用，也不要在可能危及人身或财产的场合使用。** 接线、配置和是否符合当地法规，由使用者自己负责。

---

# T2CAN Universal Unlock v3.30.3

这块固件跑在 **微雪 ESP32-S3-CAN-2CH** 上（板载天线版和外置天线版 ESP32-S3-CAN-2CH-U 是同一块板）。仪表板默认是中文。

功能和车型配置来自原项目 [T2CAN Universal Unlock](https://github.com/06066060606060/t2can-universal-unlock)。感谢原作者 **XBmod**，以及 Mick、LP_YL、Sungho Ahn、maertems 等贡献者。这里只改了这块板的引脚和编译适配，车辆功能逻辑没有改。

**版本日期：** 2026-11-20  
**[中文仪表板预览](https://06066060606060.github.io/t2can-universal-unlock/index-zh-cn.html)**  
**交流：** https://discord.gg/euPbYG8Npc

---

## 接线

板子只有两路 CAN。车上有车身、底盘、Party 三路，一次只能接其中两路。H 接 CAN High，L 接 CAN Low，两根不能对调。

| 固件里的名字 | 板子螺丝端子 | 控制器 |
|---|---|---|
| CAN B | **CAN_1** 的 H / L | ESP32-S3 TWAI，TX 15，RX 16 |
| CAN A | **CAN_2** 的 H / L | XL2515（兼容 MCP2515，16 MHz），CS 17，SCLK 21，MOSI 41，MISO 42 |

CAN_2 上的芯片没有接到复位引脚，启动时走 SPI 复位命令。

### 车辆侧插头

面对车辆侧插头，用到的针脚如下。

| 针脚 | 信号 | 接到板子 |
|---|---|---|
| 13 | 底盘 CAN High | CAN_1 的 H（标准 3/Y） |
| 14 | 底盘 CAN Low | CAN_1 的 L（标准 3/Y） |
| 9 | 车身 CAN High | 见下面两种接法 |
| 10 | 车身 CAN Low | 见下面两种接法 |
| 2 | Party CAN High | 见下面两种接法 |
| 3 | Party CAN Low | 见下面两种接法 |
| 1 | +12V | 不接到 CAN 端子 |
| 20 | 地 GND | 不接到 CAN 端子 |

### 标准 Model 3 / Model Y：车身 + 底盘

要用自动变道、ADV EAP，接车身和底盘。Party 的 2、3 空着。

| 车辆针脚 | 板子端子 |
|---|---|
| 9 车身 CAN High | CAN_2 的 H |
| 10 车身 CAN Low | CAN_2 的 L |
| 13 底盘 CAN High | CAN_1 的 H |
| 14 底盘 CAN Low | CAN_1 的 L |

设置里选对应车型，连接方式选 **车身 CAN + 底盘 CAN**。2023 款带转向拨杆的 Model 3 选 **Model 3 旧款**，转向灯选 **转向拨杆**。焕新版 Model 3 Highland 再按实车选择有拨杆或无拨杆。

接好后首页 CAN A 显示车身，CAN B 显示底盘。两张卡都要出现报文速率。还停在「等待中 / 尚无报文」，功能不会动。

### 标准 Model 3 / Model Y：Party + 底盘（免打扰）

免打扰（NAG 提醒抑制）走 Party。底盘不动，把 CAN_2 从车身改接到 Party。车身的 9、10 拆掉。

| 车辆针脚 | 板子端子 |
|---|---|
| 2 Party CAN High | CAN_2 的 H |
| 3 Party CAN Low | CAN_2 的 L |
| 13 底盘 CAN High | CAN_1 的 H |
| 14 底盘 CAN Low | CAN_1 的 L |

设置里连接方式改成 **PARTY CAN + 底盘 CAN**。首页 CAN A 应显示 PARTY，CAN B 仍是底盘，两路都要有报文。这种接法可以用 NAG，ADV EAP 不可用。

### Model Y L、Model S/X MCU2 HW3

这两款是固定的 **PARTY CAN A + 车身（VH）CAN B**，不接底盘。

| 车辆针脚 | 板子端子 |
|---|---|
| 2 Party CAN High | CAN_2 的 H |
| 3 Party CAN Low | CAN_2 的 L |
| 9 车身 CAN High | CAN_1 的 H |
| 10 车身 CAN Low | CAN_1 的 L |

### 供电和终端电阻

开发板用 USB-C 供电。车辆插头上的 1（+12V）和 20（地）不要接到 CAN_1、CAN_2 的 H/L 上。

这块板默认不焊 120 Ω 终端电阻。车上的总线两端已经有终端，从中间分出来的这两根线不要再并一个 120 Ω。

---

## 打开仪表板

开发板上电后会开一个热点。

| 项目 | 默认值 |
|---|---|
| 热点名称 | `T2CAN-****`（后四位是这块板 AP MAC 的后两个字节） |
| 密码 | `12345678` |
| 地址 | http://192.168.4.1 |

手机连上热点，用浏览器打开上面的地址。本仓库刷进去的面板是中文，标题是「TESLA 解锁」。热点名称和密码可以在仪表板里改，改完只重启热点，CAN 和蓝牙继续跑。

第一次上电要先保存车型。没保存之前，固件不发 CAN，也不开蓝牙，只有热点和车型设置页。

---

## 车型

| 配置 | 免打扰 NAG | ADV EAP | EU Unlock |
|---|:---:|:---:|:---:|
| Model Y L · Party + 车身 | ✅ | ✅ | ✅ |
| Model S/X MCU2 HW3 · Party + 车身 | ✅ | ✅ | ✅ |
| 标准 Model 3/Y · 车身 + 底盘 | — | ✅ | ✅ |
| 标准 Model 3/Y · Party + 底盘 | ✅ | — | ✅ |

---

## 主要功能

- 一套固件覆盖 Model 3 / Y / Y L，以及 Model S/X MCU2 HW3。车型决定接哪两路 CAN、转向灯走哪条报文。
- **ADV EAP：** 车辆请求变道时自动拨转向灯，延时可以在仪表板里改。屏幕、开门键或 S3XY 按键都能取消。
- **EU Unlock：** 放宽欧洲 R79 相关限制，召唤距离可到约 ±85 m。
- **免打扰：** 减轻自动辅助驾驶期间「手握方向盘」的提示。标准 3/Y 要接 Party + 底盘。
- 最多登记 3 个 S3XY 蓝牙按键。蓝牙总开关可以运行中关掉，已保存的设备和按键映射还在。
- 仪表板分首页、设备、设置、实验四页。实验页只做观察和导出，不会把录到的报文再发回车上。

更完整的版本记录见原项目 [Changelog](https://github.com/06066060606060/t2can-universal-unlock/blob/main/CHANGELOG.md)。

---

## 支持原作者

<p align="left">
  <a href="https://tesla-mods.fkey.id/">
    <img height="30" alt="Donate with Crypto" src="https://img.shields.io/badge/Crypto-Donate-F7931A?style=for-the-badge&amp;logo=bitcoin&amp;logoColor=white">
  </a>
  <a href="https://www.paypal.com/donate/?hosted_button_id=Q2YMMMJYTAPJE">
    <img height="30" alt="Donate with PayPal" src="https://img.shields.io/badge/PayPal-Donate-00457C?style=for-the-badge&amp;logo=paypal&amp;logoColor=white">
  </a>
  <a href="https://www.buymeacoffee.com/xbmod">
    <img height="30" alt="Buy Me a Coffee" src="https://cdn.buymeacoffee.com/buttons/v2/default-yellow.png">
  </a>
</p>
