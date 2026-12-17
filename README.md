# 钩爪护臂（Grapple Bracer）

基于 [Asdolg 的 Satisfactory-AsgGrapplingHook](https://github.com/AsdolgTheMaker/Satisfactory-AsgGrapplingHook) 改造的《幸福工厂》腕部钩爪 mod（DRG 风格第一人称腕甲）。

- 玩法：手部装备槽装备，按住左键发射钩爪并拉向命中点，到点后挂住；松左键落下并收回。
- 射程 100 m，拉人 35 m/s；飞行中无重力不继承速度，命中前松手直接收回。
- 只保留左键操作；旧版的 E/R 伸缩、MAM 升级树、设置面板已移除。
- 仅单人游玩可用：联机同步和其他玩家视角的腕甲（3P）未实现，暂不支持多人/专用服务器；联机中其他玩家看不到旧钩爪枪，也看不到腕甲，只能看到飞出的爪头和绳索。

## 解锁与制作

- HUB 里程碑：**Tier 4**，成本 10 强化铁板 + 200 螺丝 + 100 电线 + 2 转子。
- 装备车间 / 制造机配方：5 强化铁板 + 120 螺丝 + 20 电线 + 1 转子。

## 操作

- 按住左键：发射钩爪 → 牵引拉近 → 到达后挂住（不掉落）。
- 挂住时松开左键：解除牵引并收回。
- 切走、卸下、建造、载具等状态会自动断开并保留当前速度。
- 准星：装备时恒显示白环 + 三白楔；射线 100 m 内命中有可钩物时变成白橙交替六楔环。

## 音效与致谢

- **Fire**：游戏原版射棒枪发射音（`Play_T_RebarGun_Fire`）。
- **Retract / pull reel loop**：*FISHING REEL_Heavy Fishing Reel Sound Effect (SFX).wav* by **GuntherDorksen**, licensed under [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/), source: https://freesound.org/s/328060/ （已裁剪为无缝循环，运行时随机音高）。
- **Reset ding**：*GUNMech_M1 GARAND CLIP EJECT_MP.wav* by **MPierluissi**, CC0, source: https://freesound.org/s/460848/ （已裁剪）。
- 原版 mod：**Asdolg** — https://github.com/AsdolgTheMaker/Satisfactory-AsgGrapplingHook （原作者已同意二开并已添加 [WTFPL 许可证](https://github.com/AsdolgTheMaker/Satisfactory-AsgGrapplingHook/blob/main/LICENSE)；本改版版权与再分发事宜以原作者为准）。

## 源码

https://github.com/4sDriven/WristGrapple
