// Copyright 2026 朱旭. All rights reserved.

#include "src/service/inventory_service.h"

#include <cstdint>





namespace ticket {

Result InventoryService::Lock(TicketType* type, int qty) {
  if (type == nullptr) return Result::Fail("票种不存在");
  if (qty <= 0) return Result::Fail("购票数量不合法");
  if (type->status == TicketTypeStatus::kStopped) {
    return Result::Fail("该票种已停售");
  }
  if (type->Available() < qty) {
    return Result::Fail("票已售罄，可加入候补");
  }
  type->stock_locked += qty;
  core_.store.dirty = true;
  return Result::Ok();
}

void InventoryService::ReleaseLock(TicketType* type, int qty) {
  if (type == nullptr || qty <= 0) return;
  type->stock_locked -= qty;
  if (type->stock_locked < 0) type->stock_locked = 0;
  core_.store.dirty = true;
}

void InventoryService::ConfirmSale(TicketType* type, int qty) {
  if (type == nullptr || qty <= 0) return;
  type->stock_locked -= qty;
  if (type->stock_locked < 0) type->stock_locked = 0;
  type->stock_sold += qty;
  core_.store.dirty = true;
}

void InventoryService::ReturnOne(TicketType* type) {
  if (type == nullptr) return;
  if (type->stock_sold > 0) --type->stock_sold;
  core_.store.dirty = true;
}

void InventoryService::RefreshStatus(TicketType* type, int64_t now) {
  if (type == nullptr) return;
  const Activity* act = core_.store.FindActivity(type->activity_id);
  const Session* session = core_.store.FindSession(type->session_id);
  if (act == nullptr || session == nullptr) return;
  if (session->status == SessionStatus::kCancelled) return;
  if (type->status == TicketTypeStatus::kStopped) return;
  if (now >= act->sale_start && type->status == TicketTypeStatus::kPendingSale) {
    type->status = TicketTypeStatus::kOnSale;
  }
  if (type->status == TicketTypeStatus::kOnSale && type->Available() <= 0) {
    type->status = TicketTypeStatus::kSoldOut;
  }
  if (type->status == TicketTypeStatus::kSoldOut && type->Available() > 0) {
    type->status = TicketTypeStatus::kOnSale;
  }
}

int InventoryService::SoldOfSession(int session_id) const {
  int sold = 0;
  for (const auto& t : core_.store.ticket_types) {
    if (t.session_id == session_id) sold += t.stock_sold;
  }
  return sold;
}

}  // namespace ticket
