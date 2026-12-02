#pragma once
#include <string>
#include <vector>
#include <cstdint>
#include <functional>

namespace ne {

// 钻石梯度 -> price_rank (2026-11 实测)
struct Tier { int price; int rank; };
extern const Tier kTiers[];
extern const int kTierCount;

int RankOfPrice(int price);       // 找不到返回 -1
int PriceOfRank(int rank);        // 找不到返回 -1

struct UploadResult {
    std::string infoJson;   // 上传服务返回的原始 JSON 文本(body 字段用)
    std::string sign;       // x-ntes-signature
    std::string url;        // 文件 URL
    int picW = 0, picH = 0;
};

struct CreateParams {
    std::string resName;
    std::string bodyType = "normal";   // normal / slim
    std::string priceType = "free";    // free / diamond
    int price = 0;
    int priceRank = -1;
    std::string intro;                 // 简介(纯文本, 内部转 HTML)
    int subType = 13;
};

struct Options {
    std::string cookie;
    std::string proxy;     // 空=直连
    int timeoutMs = 40000;
};

struct Progress {
    std::function<void(const std::string&)> onStep;
    // 创建资源成功(拿到 itemId)但还没送审时回调, 让 UI 能记录草稿
    std::function<void(const std::string& itemId)> onCreated;
};

// 简化后的错误
struct Error {
    std::string title;    // 一句话人话
    std::string detail;   // 原始细节(写日志用)
    std::string action;   // 建议操作
    bool ok() const { return title.empty(); }
};

// 各步骤
bool GetToken(const Options& opt, const std::string& fileType,
              std::string& token, std::string& uploadUrl, Error& err);

bool UploadFile(const Options& opt, const std::vector<uint8_t>& data,
                const std::string& filename, const std::string& fileType,
                UploadResult& out, Error& err);

bool CreateItem(const Options& opt, const CreateParams& p,
                const UploadResult& skin, const UploadResult& icon,
                std::string& itemId, Error& err);

bool ApplyReview(const Options& opt, const std::string& itemId, Error& err);

// 完整链路
struct FullResult {
    std::string itemId;
    bool reviewed = false;
};

bool UploadSkin(const Options& opt, const std::vector<uint8_t>& skinPng,
                const std::vector<uint8_t>& iconPng, const CreateParams& p,
                FullResult& out, Error& err, Progress* prog = nullptr);

// 测试 Cookie(只取 token, 零副作用)
bool TestCookie(const Options& opt, Error& err);

// 实时后台审核状态: GET /items/categories/pe, 返回 itemId->status 映射的 JSON 文本
// (主线程负责解析与展示; 这里只做网络)
struct ItemStatus {
    std::string itemId;
    std::string name;
    std::string status;      // init/preparing/reviewing/accept/reject/online/...
    std::string feedback;    // 驳回理由(若有)
    std::string normalNumber; // 后台编号(取末6位为组件码)
    std::string code6;        // 6位组件码
    std::string priceType;    // free/diamond
    int price = 0;
    std::string createTime;
    bool passed = false;      // accept/online/appoint_online
    std::string statusCn;     // 中文状态
};

// 拉全量(自动分页 start/span)
bool FetchItemStatuses(const Options& opt, std::vector<ItemStatus>& out, Error& err);
bool FetchItemStatusesPaged(const Options& opt, std::vector<ItemStatus>& out, int& totalCount, Error& err);

// 删除: DELETE /items/categories/pe/{id}
bool DeleteItem(const Options& opt, const std::string& itemId, Error& err);

// 上架: PUT /items/categories/pe/{id}/online
bool PublishItem(const Options& opt, const std::string& itemId, Error& err);

// 收入: GET /incomes?platform=pe
struct IncomeRow {
    std::string month;
    double income = 0, devShare = 0, diamond = 0;
};
bool FetchIncomes(const Options& opt, std::vector<IncomeRow>& out, Error& err);

// 单条详情
struct ItemDetail {
    std::string itemId, name, status, statusCn, normalNumber, code6;
    std::string priceType, intro, createTime, skinUrl, iconUrl;
    int price = 0, priceRank = -1;
    std::string bodyType;
    bool ok = false;
};
bool FetchItemDetail(const Options& opt, const std::string& itemId, ItemDetail& out, Error& err);

std::string StatusCn(const std::string& s);

// 对单个草稿补送审(失败重传用): PUT /items/categories/pe/{id}/apply_review
bool RetryApplyReview(const Options& opt, const std::string& itemId, Error& err);


// 把网易的原始错误体转成人话
Error SimplifyError(const std::string& body, int httpStatus = 0);

std::string TextToHtml(const std::string& text);
std::string MaskCookie(const std::string& cookie);

} // namespace ne
