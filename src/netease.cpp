#include "netease.h"
#include "http.h"
#include "json.h"
#include <chrono>
#include <algorithm>
#include <cstdio>
#include <sstream>

namespace ne {

const Tier kTiers[] = {
    {300, 0}, {600, 1}, {1000, 2}, {2000, 3},
    {5000, 4}, {10000, 5}, {20000, 6}
};
const int kTierCount = (int)(sizeof(kTiers) / sizeof(kTiers[0]));

int RankOfPrice(int price) {
    for (int i = 0; i < kTierCount; ++i) if (kTiers[i].price == price) return kTiers[i].rank;
    return -1;
}
int PriceOfRank(int rank) {
    for (int i = 0; i < kTierCount; ++i) if (kTiers[i].rank == rank) return kTiers[i].price;
    return -1;
}

static const char* kApi = "https://mc-launcher.webapp.163.com";
static const char* kReferer = "https://mcdev.webapp.163.com/";
static const char* kUa = "Mozilla/5.0 (Windows NT 10.0; Win64; x64) Chrome/120.0";

static net::Request BaseReq(const Options& opt, const std::string& url, const std::string& method = "GET") {
    net::Request r;
    r.url = url;
    r.method = method;
    r.proxy = opt.proxy;
    r.timeoutMs = opt.timeoutMs;
    r.headers = {
        {"Cookie", opt.cookie},
        {"Referer", kReferer},
        {"Accept", "application/json, text/plain, */*"},
        {"User-Agent", kUa},
    };
    return r;
}

std::string MaskCookie(const std::string& cookie) {
    if (cookie.size() <= 16) return cookie.empty() ? "(未设置)" : "(已设置)";
    return "(已设置 " + std::to_string(cookie.size()) + " 字符)";
}

std::string TextToHtml(const std::string& text) {
    if (text.empty()) return "";
    std::string h = "<p>";
    for (char c : text) {
        if (c == '\n') h += "</p><p>";
        else if (c == '<') h += "&lt;";
        else if (c == '>') h += "&gt;";
        else if (c == '&') h += "&amp;";
        else h += c;
    }
    h += "</p>";
    return h;
}

// ---------- 错误简化 ----------
static bool IsServerBusy(const std::string& msg) {
    return msg.find("服务器异常") != std::string::npos;
}

Error SimplifyError(const std::string& body, int httpStatus) {
    Error e;
    e.detail = body;

    if (body.empty()) {
        if (httpStatus == 0) { e.title = "网络无响应"; e.action = "检查代理是否开启, 或稍后重试"; }
        else { e.title = "服务端返回空响应(HTTP " + std::to_string(httpStatus) + ")"; }
        return e;
    }

    json::Value v = json::Parse(body);
    if (!v.isObj()) {
        if (body.find("<html") != std::string::npos) {
            e.title = "请求打到了网页地址(接口可能已变更)";
            e.action = "确认后台版本是否更新";
        } else {
            e.title = "返回内容无法解析";
        }
        return e;
    }

    std::string status = v.getStr("status");
    std::string msg = v.getStr("msg");

    // 优先取 errors 里的具体字段错误
    if (auto errs = v.get("errors"); errs && errs->isObj()) {
        for (auto& kv : errs->obj) {
            if (kv.second.isArr() && !kv.second.arr.empty()) {
                std::string f = kv.first;
                std::string m = kv.second.arr[0].str;
                if (f == "_schema") {
                    if (m.find("体型") != std::string::npos) {
                        e.title = "皮肤体型不正确"; e.action = "选「Steve 宽臂」或「Alex 细臂」";
                    } else if (m.find("价格不能为0") != std::string::npos) {
                        e.title = "付费资源价格不能填 0"; e.action = "选择钻石档位或改为免费";
                    } else if (m.find("倍数") != std::string::npos) {
                        e.title = "价格必须是 10 的倍数"; e.action = "使用下拉里的标准档位";
                    } else if (m.find("重名") != std::string::npos) {
                        e.title = "资源名重复"; e.action = "换一个资源名(可加编号)";
                    } else {
                        e.title = m;
                    }
                } else if (f == "body_type") {
                    e.title = "体型字段格式错误"; e.action = "改用 normal / slim";
                } else {
                    e.title = f + ": " + m;
                }
                return e;
            }
        }
    }

    if (IsServerBusy(msg)) {
        e.title = "Cookie 无效或已过期";
        e.action = "重新登录 mcdev.webapp.163.com 后重新抓 Cookie";
        return e;
    }
    if (msg.find("请选择定价档位") != std::string::npos) {
        e.title = "缺少定价档位"; e.action = "用下拉选择标准钻石档位";
        return e;
    }
    if (msg.find("定价类型不符合要求") != std::string::npos) {
        e.title = "定价类型不支持"; e.action = "皮肤只支持「免费」或「钻石」";
        return e;
    }
    if (msg.find("重名") != std::string::npos) {
        e.title = "资源名重复"; e.action = "换一个资源名";
        return e;
    }
    if (msg.find("Require Token") != std::string::npos) {
        e.title = "上传凭证位置错误"; e.action = "内部错误, 请反馈";
        return e;
    }
    if (!msg.empty()) { e.title = msg; return e; }

    if (status == "ok") { e.title = ""; return e; }
    if (!status.empty()) { e.title = "请求失败(" + status + ")"; return e; }

    e.title = "未知错误";
    return e;
}

// ---------- 取 token ----------
bool GetToken(const Options& opt, const std::string& fileType,
              std::string& token, std::string& uploadUrl, Error& err) {
    std::string url = std::string(kApi) + "/filepicker/file_token?file_type=" +
                      net::UrlEncode(fileType) + "&secure=false";
    net::Response r = net::Send(BaseReq(opt, url));
    if (!r.error.empty()) {
        err.title = "网络请求失败";
        err.detail = r.error;
        err.action = "检查代理(7940/7890)是否可用";
        return false;
    }
    json::Value v = json::Parse(r.body);
    if (v.getStr("status") != "ok") { err = SimplifyError(r.body, r.status); return false; }

    auto d = v.get("data");
    if (!d || !d->isObj()) { err.title = "返回缺少 data"; err.detail = r.body; return false; }
    token = d->getStr("token");
    if (token.empty()) { err.title = "返回缺少 token"; err.detail = r.body; return false; }

    // 解析 meta(base64 的 JSON)
    uploadUrl.clear();
    size_t colon = token.rfind(':');
    if (colon != std::string::npos) {
        std::string b64 = token.substr(colon + 1);
        // base64 解码
        static const std::string chars =
            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
        std::string meta;
        int val = 0, bits = -8;
        for (char c : b64) {
            if (c == '=') break;
            size_t idx = chars.find(c);
            if (idx == std::string::npos) continue;
            val = (val << 6) + (int)idx;
            bits += 6;
            if (bits >= 0) { meta += (char)((val >> bits) & 0xFF); bits -= 8; }
        }
        json::Value mv = json::Parse(meta);
        uploadUrl = mv.getStr("url");
    }
    if (uploadUrl.empty()) { err.title = "凭证里没有上传地址"; err.detail = token.substr(0, 60); return false; }
    return true;
}

// ---------- 上传文件 ----------
bool UploadFile(const Options& opt, const std::vector<uint8_t>& data,
                const std::string& filename, const std::string& fileType,
                UploadResult& out, Error& err) {
    std::string token, upUrl;
    if (!GetToken(opt, fileType, token, upUrl, err)) return false;

    auto nowUs = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
    std::string boundary = "----cpp" + std::to_string((unsigned long long)nowUs);
    std::string body;
    auto addField = [&](const std::string& name, const std::string& val) {
        body += "--" + boundary + "\r\n";
        body += "Content-Disposition: form-data; name=\"" + name + "\"\r\n\r\n";
        body += val + "\r\n";
    };
    addField("Authorization", token);   // 必须表单字段
    body += "--" + boundary + "\r\n";
    body += "Content-Disposition: form-data; name=\"fpfile\"; filename=\"" + filename + "\"\r\n";
    body += "Content-Type: image/png\r\n\r\n";
    body.append((const char*)data.data(), data.size());
    body += "\r\n--" + boundary + "--\r\n";

    net::Request r = BaseReq(opt, upUrl, "POST");
    r.body = std::move(body);
    r.contentType = "multipart/form-data; boundary=" + boundary;
    net::Response resp = net::Send(r);

    if (!resp.error.empty()) {
        err.title = "文件上传网络失败";
        err.detail = resp.error;
        err.action = "检查代理与网络";
        return false;
    }
    if (resp.status != 200) {
        err.title = "文件上传被拒绝(HTTP " + std::to_string(resp.status) + ")";
        err.detail = resp.body.substr(0, 300);
        return false;
    }

    // 剥 <textarea> 壳
    std::string text = resp.body;
    std::string raw = text;
    size_t a = text.find("<textarea>");
    size_t b = text.find("</textarea>");
    if (a != std::string::npos && b != std::string::npos && b > a) {
        raw = text.substr(a + 10, b - a - 10);
    }
    out.infoJson = raw;
    out.sign = resp.headerLower("x-ntes-signature");
    if (out.sign.empty()) {
        err.title = "上传成功但缺少签名";
        err.detail = raw.substr(0, 200);
        return false;
    }

    json::Value iv = json::Parse(raw);
    out.url = iv.getStr("url");
    if (auto ps = iv.get("picSize"); ps && ps->isArr() && ps->arr.size() >= 2) {
        out.picW = (int)ps->arr[0].num;
        out.picH = (int)ps->arr[1].num;
    }
    return true;
}

static json::Value RefObj(const UploadResult& up, const std::string& fileType) {
    json::Value r = json::Value::Obj();
    r.set("body", up.infoJson);     // 原始 JSON 文本
    r.set("file_type", fileType);
    r.set("sign", up.sign);
    return r;
}

// ---------- 创建资源 ----------
bool CreateItem(const Options& opt, const CreateParams& p,
                const UploadResult& skin, const UploadResult& icon,
                std::string& itemId, Error& err) {
    std::string resName = p.resName;
    if (resName.size() < 4 || resName.substr(resName.size() - 4) != ".png")
        resName += ".png";

    json::Value form = json::Value::Obj();
    form.set("pri_type", 4);
    form.set("sub_type", p.subType);
    form.set("price_type", p.priceType);
    form.set("price", p.price);
    form.set("res_name", resName);
    form.set("item_name", p.resName);
    form.set("body_type", p.bodyType);
    form.set("available_scope", "client");
    form.set("is_original", true);
    form.set("mc_version", json::Value::Arr());
    form.set("label_type_list", json::Value::Arr());
    form.set("item_rarities", json::Value::Arr());
    form.set("collection_id", "0");
    form.set("info", p.intro.empty() ? "<p>uploaded by SkinGrabber</p>" : TextToHtml(p.intro));
    form.set("mod_version", "3.9");
    form.set("subject_id", json::Value::Null());
    form.set("discount", json::Value::Arr());

    json::Value dlc = json::Value::Obj();
    dlc.set("dlc_switch", false);
    dlc.set("dlc_type", "off");
    dlc.set("master", json::Value::Obj());
    dlc.set("slave_list", json::Value::Arr());
    form.set("dlc_info", dlc);

    if (p.priceType != "free") {
        // 实测: 付费必须带 price_rank, 且它才决定实际价格
        form.set("price_rank", p.priceRank >= 0 ? p.priceRank : 0);
    }

    json::Value chan = json::Value::Obj();
    chan.set("channel_id", 5);
    chan.set("channel_url", RefObj(icon, "image"));
    chan.set("version", 3);
    json::Value chanArr = json::Value::Arr();
    chanArr.push(chan);
    form.set("channel", chanArr);

    json::Value res = json::Value::Obj();
    res.set("add_version", true);
    res.set("mc_version", json::Value::Arr());
    res.set("res_name", resName);
    res.set("res_url", RefObj(skin, "png"));
    json::Value resArr = json::Value::Arr();
    resArr.push(res);
    form.set("res", resArr);

    std::string payload = json::Dump(form, false);

    net::Request r = BaseReq(opt, std::string(kApi) + "/items/categories/pe/upload", "POST");
    r.body = payload;
    r.contentType = "application/json;charset=UTF-8";
    net::Response resp = net::Send(r);

    if (!resp.error.empty()) {
        err.title = "创建资源网络失败";
        err.detail = resp.error;
        return false;
    }
    json::Value v = json::Parse(resp.body);
    if (v.getStr("status") != "ok") { err = SimplifyError(resp.body, resp.status); return false; }

    auto d = v.get("data");
    if (d && d->isObj()) {
        if (auto idv = d->get("item_id")) {
            if (idv->type == json::Type::String) itemId = idv->str;
            else if (idv->type == json::Type::Number) {
                char buf[32]; snprintf(buf, sizeof(buf), "%.0f", idv->num); itemId = buf;
            }
        }
    }
    if (itemId.empty()) {
        err.title = "创建成功但没返回 itemId";
        err.detail = resp.body.substr(0, 300);
        return false;
    }
    return true;
}

// ---------- 送审 ----------
bool ApplyReview(const Options& opt, const std::string& itemId, Error& err) {
    net::Request r = BaseReq(opt, std::string(kApi) + "/items/categories/pe/" + itemId + "/apply_review", "PUT");
    r.body = "{}";
    r.contentType = "application/json;charset=UTF-8";
    net::Response resp = net::Send(r);
    if (!resp.error.empty()) {
        err.title = "提交审核网络失败";
        err.detail = resp.error;
        return false;
    }
    json::Value v = json::Parse(resp.body);
    if (v.getStr("status") != "ok") { err = SimplifyError(resp.body, resp.status); return false; }
    return true;
}

// ---------- 完整链路 ----------
bool UploadSkin(const Options& opt, const std::vector<uint8_t>& skinPng,
                const std::vector<uint8_t>& iconPng, const CreateParams& p,
                FullResult& out, Error& err, Progress* prog) {
    auto step = [&](const char* s) { if (prog && prog->onStep) prog->onStep(s); };

    UploadResult skinUp, iconUp;
    step("上传皮肤本体...");
    if (!UploadFile(opt, skinPng, "skin.png", "png", skinUp, err)) return false;

    step("上传组件 ICON...");
    if (!UploadFile(opt, iconPng, "icon.png", "image", iconUp, err)) return false;

    step("创建资源...");
    if (!CreateItem(opt, p, skinUp, iconUp, out.itemId, err)) return false;

    // 创建成功即通知 UI(哪怕后面送审失败, 也能记一条草稿历史, 不丢 itemId)
    if (prog && prog->onCreated) prog->onCreated(out.itemId);

    step("提交审核...");
    if (!ApplyReview(opt, out.itemId, err)) {
        // 明确标注: 数据已上传、资源已创建, 但没送审
        err.action = "\u8d44\u6e90\u5df2\u521b\u5efa\u4e3a\u8349\u7a3f(itemId=" + out.itemId +
                     "), \u4f46\u672a\u9001\u5ba1. \u53ef\u91cd\u65b0\u63d0\u4ea4\u6216\u5230\u540e\u53f0\u624b\u52a8\u9001\u5ba1";
        return false;
    }

    out.reviewed = true;
    step("完成");
    return true;
}

bool TestCookie(const Options& opt, Error& err) {
    std::string token, url;
    return GetToken(opt, "png", token, url, err);
}

// ---------- 后台审核状态 ----------
static std::string NumToStr(const json::Value* v) {
    if (!v) return "";
    if (v->type == json::Type::String) return v->str;
    if (v->type == json::Type::Number) { char b[40]; snprintf(b, sizeof(b), "%.0f", v->num); return b; }
    return "";
}

std::string StatusCn(const std::string& s) {
    if (s == "init") return "草稿(待送审)";
    if (s == "preparing") return "系统处理中";
    if (s == "reviewing") return "审核中";
    if (s == "accept") return "审核通过";
    if (s == "appoint_online") return "定时上架中";
    if (s == "online") return "已上架";
    if (s == "reject" || s == "rejected") return "审核驳回";
    if (s == "withdrawn") return "已撤回";
    if (s == "offline") return "已下架";
    return s.empty() ? "未知" : s;
}

bool FetchItemStatusesPaged(const Options& opt, std::vector<ItemStatus>& out, int& totalCount, Error& err) {
    out.clear();
    totalCount = 0;
    int start = 0;
    const int span = 100;
    for (int guard = 0; guard < 40; ++guard) {
        std::string path = std::string(kApi) + "/items/categories/pe?start=" + std::to_string(start) +
                           "&span=" + std::to_string(span);
        net::Request r = BaseReq(opt, path);
        net::Response resp = net::Send(r);
        if (!resp.error.empty()) {
            if (out.empty()) { err.title = "查询后台列表网络失败"; err.detail = resp.error; return false; }
            break;
        }
        json::Value v = json::Parse(resp.body);
        if (v.getStr("status") != "ok") {
            if (out.empty()) { err = SimplifyError(resp.body, resp.status); return false; }
            break;
        }
        auto d = v.get("data");
        auto arr = d ? d->get("item") : nullptr;
        if (!arr || !arr->isArr() || arr->arr.empty()) break;
        auto cnt = d->get("count");
        if (cnt && cnt->type == json::Type::Number) totalCount = (int)cnt->num;
        for (auto& it : arr->arr) {
            if (!it.isObj()) continue;
            ItemStatus st;
            st.itemId = NumToStr(it.get("item_id"));
            if (st.itemId.empty()) continue;
            st.name = it.getStr("item_name");
            st.status = it.getStr("status");
            st.feedback = it.getStr("feedback");
            if (st.feedback.empty()) st.feedback = it.getStr("rich_feedback");
            st.normalNumber = NumToStr(it.get("normal_number"));
            if (st.normalNumber.size() >= 6) st.code6 = st.normalNumber.substr(st.normalNumber.size() - 6);
            st.priceType = it.getStr("price_type");
            auto pv = it.get("price");
            if (pv && pv->type == json::Type::Number) st.price = (int)pv->num;
            st.createTime = it.getStr("create_time");
            st.statusCn = StatusCn(st.status);
            st.passed = (st.status == "accept" || st.status == "online" || st.status == "appoint_online");
            out.push_back(st);
        }
        if ((int)arr->arr.size() < span) break;
        start += span;
        if (totalCount > 0 && start >= totalCount) break;
    }
    if (totalCount <= 0) totalCount = (int)out.size();
    err = Error{};
    return !out.empty();
}

bool FetchItemStatuses(const Options& opt, std::vector<ItemStatus>& out, Error& err) {
    int total = 0;
    return FetchItemStatusesPaged(opt, out, total, err);
}

bool DeleteItem(const Options& opt, const std::string& itemId, Error& err) {
    net::Request r = BaseReq(opt, std::string(kApi) + "/items/categories/pe/" + itemId);
    r.method = "DELETE";
    net::Response resp = net::Send(r);
    if (!resp.error.empty()) { err.title = "删除网络失败"; err.detail = resp.error; return false; }
    if (resp.status == 200 || resp.status == 204) { err = Error{}; return true; }
    json::Value v = json::Parse(resp.body);
    err.title = "删除被拒绝";
    err.detail = v.getStr("msg");
    if (err.detail.empty()) err.detail = resp.body.substr(0, 200);
    return false;
}

bool PublishItem(const Options& opt, const std::string& itemId, Error& err) {
    net::Request r = BaseReq(opt, std::string(kApi) + "/items/categories/pe/" + itemId + "/online");
    r.method = "PUT";
    r.body = "{}";
    r.contentType = "application/json";
    net::Response resp = net::Send(r);
    if (!resp.error.empty()) { err.title = "上架网络失败"; err.detail = resp.error; return false; }
    json::Value v = json::Parse(resp.body);
    if (v.getStr("status") == "ok") { err = Error{}; return true; }
    err.title = "上架被拒绝";
    err.detail = v.getStr("msg");
    if (err.detail.empty()) err.detail = resp.body.substr(0, 200);
    return false;
}

bool FetchIncomes(const Options& opt, std::vector<IncomeRow>& out, Error& err) {
    out.clear();
    net::Request r = BaseReq(opt, std::string(kApi) + "/incomes?platform=pe");
    net::Response resp = net::Send(r);
    if (!resp.error.empty()) { err.title = "查询收入网络失败"; err.detail = resp.error; return false; }
    json::Value v = json::Parse(resp.body);
    if (v.getStr("status") != "ok" && !v.get("data")) {
        err = SimplifyError(resp.body, resp.status);
        return false;
    }
    auto d = v.get("data");
    auto arr = d ? d->get("incomes") : nullptr;
    if (!arr || !arr->isArr()) { err.title = "收入列表为空"; return false; }
    auto num = [](const json::Value* p) -> double {
        if (!p) return 0.0;
        if (p->type == json::Type::Number) return p->num;
        if (p->type == json::Type::String) return atof(p->str.c_str());
        return 0.0;
    };
    for (auto& it : arr->arr) {
        if (!it.isObj()) continue;
        IncomeRow row;
        row.month = it.getStr("data_month");
        row.income = num(it.get("income"));
        row.devShare = num(it.get("developer_share"));
        row.diamond = num(it.get("diamond"));
        if (row.month.empty()) continue;
        out.push_back(row);
    }
    err = Error{};
    return true;
}

bool FetchItemDetail(const Options& opt, const std::string& itemId, ItemDetail& out, Error& err) {
    net::Request r = BaseReq(opt, std::string(kApi) + "/items/categories/pe/" + itemId);
    net::Response resp = net::Send(r);
    if (!resp.error.empty()) { err.title = "读取详情网络失败"; err.detail = resp.error; return false; }
    json::Value v = json::Parse(resp.body);
    if (v.getStr("status") != "ok") { err = SimplifyError(resp.body, resp.status); return false; }
    auto d = v.get("data");
    if (!d) { err.title = "详情为空"; return false; }
    out.itemId = itemId;
    out.name = d->getStr("item_name");
    out.status = d->getStr("status");
    out.statusCn = StatusCn(out.status);
    out.normalNumber = NumToStr(d->get("normal_number"));
    if (out.normalNumber.size() >= 6) out.code6 = out.normalNumber.substr(out.normalNumber.size() - 6);
    out.priceType = d->getStr("price_type");
    out.intro = d->getStr("item_intro");
    out.createTime = d->getStr("create_time");
    out.bodyType = d->getStr("body_type");
    auto pv = d->get("price");
    if (pv && pv->type == json::Type::Number) out.price = (int)pv->num;
    auto rv = d->get("price_rank");
    if (rv && rv->type == json::Type::Number) out.priceRank = (int)rv->num;
    out.ok = true;
    err = Error{};
    return true;
}

bool RetryApplyReview(const Options& opt, const std::string& itemId, Error& err) {
    return ApplyReview(opt, itemId, err);
}


} // namespace ne
