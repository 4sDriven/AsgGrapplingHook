# WristGrapple（钩爪护臂）

一个《幸福工厂》的 DRG 风格腕部钩爪 mod。没有枪，也不用多记按键——手腕上套着一副黄黑配色的腕甲，对准目标按住左键，钩爪就会拽着你飞过去。

这是基于 **Asdolg** 原作 **AsgGrapplingHook** 的改版：https://github.com/AsdolgTheMaker/Satisfactory-AsgGrapplingHook 。非常感谢 Asdolg 做出原版 mod，也感谢他大方同意大家二开、魔改；mod 引用已经改名为 `WristGrapple`，原仓库现在也带了 WTFPL 许可证。

## 玩法

- **对准、按住、飞过去**：按住左键发射钩爪，100 m 内抓到能钩的东西后以 35 m/s 把人拽过去，到点自动挂住；松开左键就脱钩并收回。
- **一个键搞定**：所有操作只有左键。旧版的 E/R 伸缩、MAM 研究树、升级链和设置面板都删掉了。
- **腕甲外观**：新的腕甲基座模型、弹簧卷线器、爪头、装备动画、音效和物品图标。
- **准星**：平时是白环 + 三个白楔；100 m 内瞄到可钩物时变成白橙交替的六楔环。
- 放在手部装备槽里用。

## 解锁与制作

- HUB 里程碑 **Tier 4**：10 强化铁板 + 200 螺丝 + 100 电线 + 2 转子。
- 装备车间 / 制造机配方：5 强化铁板 + 120 螺丝 + 20 电线 + 1 转子。

## 注意

- **仅单人可用**。联机同步和其他玩家视角的腕甲（3P）没做，别拿去联机或专用服务器用。联机时其他玩家看不到旧钩爪枪，也看不到腕甲，只能看到爪头和绳索。
- 切物品、卸下、进建造模式、上载具时会自动断开，并保留当前速度。

## 音效与致谢

- **Fire**：游戏原版射棒枪发射音（`Play_T_RebarGun_Fire`）。
- **Retract / pull reel loop**：*FISHING REEL_Heavy Fishing Reel Sound Effect (SFX).wav* by **GuntherDorksen**，[CC BY 3.0](https://creativecommons.org/licenses/by/3.0/)，来源：https://freesound.org/s/328060/ （已裁剪为无缝循环，运行时随机音高）。
- **Reset ding**：*GUNMech_M1 GARAND CLIP EJECT_MP.wav* by **MPierluissi**，CC0，来源：https://freesound.org/s/460848/ （已裁剪）。
- **原版 mod**：**Asdolg** — https://github.com/AsdolgTheMaker/Satisfactory-AsgGrapplingHook （感谢原作者！原仓库已添加 [WTFPL 许可证](https://github.com/AsdolgTheMaker/Satisfactory-AsgGrapplingHook/blob/main/LICENSE)）。

## 源码

https://github.com/4sDriven/WristGrapple
