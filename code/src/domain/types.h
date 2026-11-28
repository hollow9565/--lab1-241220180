// Copyright 2026 朱旭. All rights reserved.
// 领域模型：活动票务与报名系统的全部业务实体与状态枚举。
// 对应实验二《UML 类图》中的 17 个核心类，字段与 REQ-030 的数据要求一致。

#ifndef TICKET_DOMAIN_TYPES_H_
#define TICKET_DOMAIN_TYPES_H_

#include <string>
#include <vector>

namespace ticket {

// ---------- 角色与状态枚举 ----------
enum class Role {
  kParticipant = 0,
  kOrganizer = 1,
  kChecker = 2,
  kAdmin = 3,
};

// 活动状态：草稿→待审核→审核通过/不通过→已发布→已下架/已结束/已取消
enum class ActivityStatus {
  kDraft = 0,
  kPending = 1,
  kApproved = 2,
  kRejected = 3,
  kPublished = 4,
  kOffline = 5,
  kEnded = 6,
  kCancelled = 7,
};

// 场次状态：待开售→售票中→售罄→已结束，可取消
enum class SessionStatus {
  kPendingSale = 0,
  kOnSale = 1,
  kSoldOut = 2,
  kEnded = 3,
  kCancelled = 4,
};

// 票种状态：待开售→在售→售罄/停售
enum class TicketTypeStatus {
  kPendingSale = 0,
  kOnSale = 1,
  kSoldOut = 2,
  kStopped = 3,
};

// 订单状态：待支付→已支付→已出票→已使用/已退款/已取消，异常态
enum class OrderStatus {
  kPendingPay = 0,
  kPaid = 1,
  kIssued = 2,
  kUsed = 3,
  kRefunded = 4,
  kCancelled = 5,
  kIssueError = 6,
};

// 票状态：已出票→已使用/退款中/已退款/缺席/已取消
enum class TicketStatus {
  kIssued = 0,
  kUsed = 1,
  kRefunding = 2,
  kRefunded = 3,
  kAbsent = 4,
  kCancelled = 5,
};

enum class WaitlistStatus {
  kWaiting = 0,
  kPromoted = 1,
  kExpired = 2,
  kCancelled = 3,
};

enum class RefundStatus {
  kApplying = 0,
  kRefunding = 1,
  kRefunded = 2,
  kFailed = 3,
};

enum class CheckinMethod {
  kQr = 0,
  kManual = 1,
  kOffline = 2,
};

// ---------- 实体 ----------
struct User {
  int id = 0;
  std::string name;
  std::string phone;
  std::string password;
  std::vector<Role> roles;   // REQ-004：一个用户可有多个角色
  Role current_role = Role::kParticipant;
  bool enabled = true;
};

struct Activity {
  int id = 0;
  std::string code;
  std::string name;
  std::string category;
  std::string city;
  std::string venue;
  std::string address;
  std::string intro;
  std::string organizer;
  std::string contact;
  std::string phone;
  int organizer_id = 0;
  ActivityStatus status = ActivityStatus::kDraft;
  long long sale_start = 0;        // 开售时间（epoch 秒）
  std::string reject_reason;       // 驳回原因（REQ-006）
  bool poster_uploaded = false;    // 封面海报（REQ-005）
  bool has_change_pending = false;  // 是否存在待审核的变更
};

struct Session {
  int id = 0;
  int activity_id = 0;
  long long start_time = 0;
  int capacity = 0;
  SessionStatus status = SessionStatus::kPendingSale;
};

struct TicketType {
  int id = 0;
  int session_id = 0;
  int activity_id = 0;
  std::string name;
  long long price_cents = 0;
  int stock_total = 0;
  int stock_sold = 0;
  int stock_locked = 0;
  int limit_per_user = 4;
  bool real_name = true;
  TicketTypeStatus status = TicketTypeStatus::kPendingSale;

  int Available() const { return stock_total - stock_sold - stock_locked; }
};

struct Order {
  int id = 0;
  std::string order_no;
  std::string request_no;   // REQ-032：幂等键
  int user_id = 0;
  int activity_id = 0;
  int session_id = 0;
  int ticket_type_id = 0;
  int quantity = 0;
  long long amount_cents = 0;
  OrderStatus status = OrderStatus::kPendingPay;
  long long created_at = 0;
  long long expire_at = 0;
  long long paid_at = 0;
  // 观演人快照：name|证件后四位，多条以 ';' 分隔，支付出票时逐条生成票。
  std::string attendee_snapshot;
};

struct Ticket {
  int id = 0;
  std::string ticket_no;
  int order_id = 0;
  int session_id = 0;
  int ticket_type_id = 0;
  std::string attendee_name;
  std::string id_tail;        // 证件后四位（脱敏，REQ-042）
  std::string qr_token;       // 动态二维码令牌（REQ-014）
  long long qr_issued_at = 0;  // 令牌签发时间，30 秒刷新
  TicketStatus status = TicketStatus::kIssued;
  long long used_at = 0;
  std::string review_by;      // 人工复核人（REQ-023）
  std::string review_reason;
};

struct WaitlistEntry {
  int id = 0;
  int user_id = 0;
  int session_id = 0;
  int ticket_type_id = 0;
  long long joined_at = 0;
  long long pay_deadline = 0;
  WaitlistStatus status = WaitlistStatus::kWaiting;
  std::string promoted_order_no;
};

struct Checkin {
  int id = 0;
  std::string ticket_no;
  long long checkin_time = 0;
  CheckinMethod method = CheckinMethod::kQr;
  std::string operator_name;
  std::string note;
};

struct Refund {
  int id = 0;
  std::string refund_no;
  std::string order_no;
  std::string ticket_no;
  long long amount_cents = 0;
  RefundStatus status = RefundStatus::kApplying;
  int retry_count = 0;
  long long created_at = 0;
  long long updated_at = 0;
  std::string reason;
  bool simulated_failure = false;  // 用于演示 REQ-044 的失败分支
};

struct Notification {
  int id = 0;
  int user_id = 0;
  std::string kind;
  std::string channel;   // 站内信 / 模拟短信
  std::string content;
  long long created_at = 0;
};

struct AuditLog {
  int id = 0;
  long long time = 0;
  int operator_id = 0;
  Role role = Role::kParticipant;
  std::string action;
  std::string object_type;
  std::string object_id;
  std::string before_value;
  std::string after_value;
  std::string result;      // 成功 / 拒绝 / 失败
  std::string reason;
  std::string ip;
  std::string request_no;
  std::string trace_id;
};

// ---------- 枚举与中文名的转换 ----------
const char* ToChinese(Role v);
const char* ToChinese(ActivityStatus v);
const char* ToChinese(SessionStatus v);
const char* ToChinese(TicketTypeStatus v);
const char* ToChinese(OrderStatus v);
const char* ToChinese(TicketStatus v);
const char* ToChinese(WaitlistStatus v);
const char* ToChinese(RefundStatus v);
const char* ToChinese(CheckinMethod v);

// 字符串与枚举互转（用于持久化）
Role RoleFromInt(int v);
int RoleToInt(Role v);

}  // namespace ticket

#endif  // TICKET_DOMAIN_TYPES_H_
