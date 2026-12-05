// 按键 / 命令说明：原先是 F1 帮助小窗（ventanas.cpp）的内容，后来并入客户端设置窗的
// “帮助”标签页（ajustes_ui.cpp）。两处共用这同一份表，避免维护两份。
#pragma once

namespace lin {

inline constexpr const char* AYUDA_FILAS[][2] = {
    {"F1", "本帮助"},
    {"F2", "简易 / 原始界面"},
    {"F3 / Shift+F3", "调试叠加层 / FPS 帧率"},
    {"F4 / Shift+F4", "拾取附近物品（简易界面：相机）/ 阴影明暗"},
    {"F5-F12 / Ctrl+1..8", "使用设定的法术或物品（Alt+F10 = F10）"},
    {"Shift+F5", "切换缩放滤镜（整数/xBR/FSR/CRT）"},
    {"Ctrl+P / Shift+F12", "截图（Capture/LinC0000.bmp，简易界面：captura.bmp）"},
    {"Shift+click", "转向该方向（面向某人）"},
    {"1..0 / Alt+1..0", "快捷栏（法术、物品）"},
    {"Enter", "打开聊天 / 发送（Esc：取消）"},
    {"A", "持续攻击目标（直到死亡或移动）"},
    {"Ctrl+click", "强制攻击（NPC、其他玩家）"},
    {"/pk", "PK 模式：点击玩家即可攻击"},
    {"/exclude Name", "屏蔽 / 解除屏蔽玩家（不填名字：列出）"},
    {"/buddy, /addbuddy, /delbuddy", "好友列表"},
    {"Middle click", "选择快捷栏槽位 / 对目标使用"},
    {"Ctrl+I / A / S", "背包 / 状态 / 法术"},
    {"Tab", "背包（打开 / 关闭）"},
    {"Ctrl+C / V / Q / H", "社交 / 设置 / 重开-退出 / 本帮助"},
    {"Ctrl+T / Ctrl+O / Ctrl+X", "聊天字号（4 档）/ 聊天颜色 / PK 攻击模式（原始界面）"},
    {"Ctrl+Y / Ctrl+Z", "仅 GM：选定目标，发送操作码 83（Z 重复）"},
    {"Ctrl +/- / Ctrl 0", "放大 / 缩小 / 自动"},
    {"Arrows, mouse", "行走；点击怪物攻击"},
    {"Ctrl+click", "攻击玩家或 NPC"},
    {"Enter / Esc", "发送聊天 / 关闭窗口"},
};

}  // namespace lin
