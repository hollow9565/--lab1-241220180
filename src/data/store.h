// Copyright 2026 朱旭. All rights reserved.
// 内存数据仓库：持有全部实体、负责编号生成与文件持久化（TSV）。

#ifndef SRC_DATA_STORE_H_
#define SRC_DATA_STORE_H_

#include <cstdint>
#include <string>
#include <vector>
#include "src/domain/types.h"

namespace ticket {

class Store {
 public:
  Store();

  // 载入与保存：data_dir 下每个实体一个 .tsv 文件。
  bool Load(const std::string& data_dir);
  bool Save() const;
  void Seed(int64_t now);  // 首次运行时写入演示数据

  std::string data_dir;
  bool dirty = false;

  std::vector<User> users;
  std::vector<Activity> activities;
  std::vector<Session> sessions;
  std::vector<TicketType> ticket_types;
  std::vector<Order> orders;
  std::vector<Ticket> tickets;
  std::vector<WaitlistEntry> waitlist;
  std::vector<Checkin> checkins;
  std::vector<Refund> refunds;
  std::vector<Notification> notifications;
  std::vector<AuditLog> audit_logs;

  int next_user_id = 1;
  int next_activity_id = 1;
  int next_session_id = 1;
  int next_ticket_type_id = 1;
  int next_order_id = 1;
  int next_ticket_id = 1;
  int next_waitlist_id = 1;
  int next_checkin_id = 1;
  int next_refund_id = 1;
  int next_notification_id = 1;
  int next_audit_id = 1;

  Activity* FindActivity(int id);
  const Activity* FindActivity(int id) const;
  Session* FindSession(int id);
  const Session* FindSession(int id) const;
  TicketType* FindTicketType(int id);
  const TicketType* FindTicketType(int id) const;
  Order* FindOrder(int id);
  Order* FindOrderByNo(const std::string& order_no);
  const Order* FindOrderByNo(const std::string& order_no) const;
  Order* FindOrderByRequest(const std::string& request_no);
  Ticket* FindTicket(const std::string& ticket_no);
  const Ticket* FindTicket(const std::string& ticket_no) const;
  TicketType* FindTicketTypeBySession(int session_id, int type_id);
  User* FindUser(int id);
  const User* FindUser(int id) const;
  User* FindUserByPhone(const std::string& phone);
  WaitlistEntry* FindWaitlist(int id);
  Refund* FindRefundByNo(const std::string& refund_no);
  Checkin* FindCheckinByTicket(const std::string& ticket_no);

  std::vector<Session*> SessionsOf(int activity_id);
  std::vector<TicketType*> TicketTypesOf(int session_id);
  std::vector<TicketType*> TicketTypesOfActivity(int activity_id);
  std::vector<Ticket*> TicketsOfOrder(int order_id);
  std::vector<Ticket*> TicketsOfSession(int session_id);

  std::string NewOrderNo(int64_t now, int seq);
  std::string NewTicketNo(int64_t now, int seq);
  std::string NewRefundNo(int64_t now, int seq);
  std::string NewActivityCode(int64_t now, int seq);

 private:
  bool LoadTable(const std::string& name,
                 std::vector<std::vector<std::string>>* rows) const;
  bool SaveTable(const std::string& name,
                 const std::vector<std::vector<std::string>>& rows) const;
  void LoadMeta(const std::string& name, int* value) const;
};

}  // namespace ticket

#endif  // SRC_DATA_STORE_H_
