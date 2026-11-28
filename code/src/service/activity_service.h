// Copyright 2026 朱旭. All rights reserved.
// 活动与场次票种：草稿校验、提交审核、审核发布、下架与结束。

#ifndef TICKET_SERVICE_ACTIVITY_SERVICE_H_
#define TICKET_SERVICE_ACTIVITY_SERVICE_H_

#include <string>
#include <vector>
#include "core.h"
#include "service/result.h"

namespace ticket {

struct ActivityDraft {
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
  long long sale_start = 0;
  bool poster_uploaded = false;
};

class ActivityService {
 public:
  explicit ActivityService(Core& core) : core_(core) {}

  Result Validate(const ActivityDraft& draft) const;
  Result Create(const ActivityDraft& draft, int* activity_id);
  Result UpdateDraft(int activity_id, const ActivityDraft& draft,
                     int operator_id);
  Result AddSession(int activity_id, long long start_time, int capacity,
                    int* session_id);
  Result AddTicketType(int session_id, const std::string& name,
                       long long price_cents, int stock, bool real_name,
                       int* type_id);

  Result SubmitAudit(int activity_id, int operator_id);
  Result Approve(int activity_id, int admin_id, const std::string& note);
  Result Reject(int activity_id, int admin_id, const std::string& reason);
  Result Publish(int activity_id, int operator_id);
  Result Offline(int activity_id, int admin_id, const std::string& reason);
  Result EndActivity(int activity_id);
  Result RequestChange(int activity_id, int operator_id,
                       const std::string& fields);

  std::vector<Activity*> ByOrganizer(int organizer_id);
  std::vector<Activity*> Published();
  int StockSumOfSession(int session_id) const;
  int CapacityOfSession(int session_id) const;
  void RefreshSessionStates(long long now);

 private:
  Core& core_;
};

}  // namespace ticket

#endif  // TICKET_SERVICE_ACTIVITY_SERVICE_H_
