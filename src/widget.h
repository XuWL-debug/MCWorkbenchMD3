#pragma once
#include <d2d1.h>
#include <string>
#include <vector>
#include <functional>
#include "theme.h"

// 交互热区: 即时模式命中的最小单元
enum class HitKind { None, Button, Row, Tab, Field, Scroll, Icon };
struct Hit {
    int id = 0;
    FRect r{};
    HitKind kind = HitKind::None;
    bool enabled = true;
    int param = 0;          // 行号/索引
};

// 指针状态(由 App 维护)
struct Pointer {
    float x = 0, y = 0;
    bool down = false;
    int hoverId = 0;
    int pressedId = 0;
    float wheel = 0.f;
};

// 绘制上下文: 累积热区 + 传递指针状态
struct UICtx {
    std::vector<Hit> hits;
    Pointer ptr;
    const Palette* pal = nullptr;
    bool dark = false;

    void Clear() { hits.clear(); }
    void Add(int id, FRect r, HitKind k, bool en = true, int param = 0) {
        hits.push_back(Hit{ id, r, k, en, param });
    }
    int HitTest(float x, float y) const {
        for (auto it = hits.rbegin(); it != hits.rend(); ++it)
            if (it->enabled && InR(it->r, x, y)) return it->id;
        return 0;
    }
    bool Hover(int id) const { return ptr.hoverId == id; }
    bool Pressed(int id) const { return ptr.pressedId == id && ptr.down; }
};

namespace ui {

// Filled / Tonal / Outlined / Text
enum class BtnStyle { Filled, Tonal, Outlined, Text, Danger };

bool Button(UICtx& c, int id, FRect r, const std::wstring& label,
            BtnStyle st = BtnStyle::Filled, unsigned iconGlyph = 0,
            bool enabled = true, bool primaryFocus = false);

bool IconButton(UICtx& c, int id, FRect r, unsigned glyph, const std::wstring& tip = L"",
                bool enabled = true);

void Card(UICtx& c, FRect r, bool elevated = false, float radius = md3::R_L);
void CardHeader(UICtx& c, FRect cardR, const std::wstring& title,
                const std::wstring& trailing = L"", unsigned iconGlyph = 0);

// 统计卡: 大数字 + 标签 + 副标
void StatCard(UICtx& c, FRect r, const std::wstring& label, const std::wstring& value,
              const std::wstring& sub, unsigned glyph, uint32_t accent);

void Badge(UICtx& c, FRect r, const std::wstring& text, uint32_t bg, uint32_t fg);

// 文本输入(Outlined, 带浮动标签)
bool TextField(UICtx& c, int id, FRect r, const std::wstring& label, std::wstring& value,
               bool password = false, const std::wstring& hint = L"", bool focused = false);

// 下拉选择(点击弹出循环切换, 简单可靠)
bool Select(UICtx& c, int id, FRect r, const std::wstring& label,
            const std::vector<std::wstring>& opts, int& sel, bool enabled = true);

// 复选
bool Check(UICtx& c, int id, FRect r, const std::wstring& label, bool& val);

// 标签页 (Tab 行)
bool Tabs(UICtx& c, int idBase, FRect r, const std::vector<std::wstring>& items,
          int& sel, float itemW = 0.f);

// 表格: 返回被点击行(-1 无), dbl 双击
struct Column { std::wstring title; float w = 100.f; int align = 0; };
int Table(UICtx& c, int idBase, FRect r, const std::vector<Column>& cols,
          const std::vector<std::vector<std::wstring>>& rows,
          const std::vector<uint32_t>& rowAccent, int& scrollY, int& selRow,
          bool& dblClick, float rowH = 40.f);

void ScrollBar(UICtx& c, int id, FRect track, int contentH, int viewH, int& scrollY);

// 原生 Canvas 折线图
void LineChart(UICtx& c, FRect r, const std::vector<float>& vals,
               const std::vector<std::wstring>& labels, uint32_t lineColor);

// 进度条
void Progress(UICtx& c, FRect r, float pct, uint32_t color);

void Divider(UICtx& c, FRect r);

} // namespace ui
