// ARMOR-NODE-SOLAR-HMI host tests - the book of what the equipment answered about itself: a new answer, a repeated one, a changed one that moves the rest, the printable-only rule, the
// limits of the book and the JSON of the copy the owner exports.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#include <string>

#include "../core/reply_book.hpp"
#include "check.hpp"

using armor::solar::ReplyBook;

static bool has(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

int main() {
  ReplyBook book;
  CHECK(book.empty() && book.size() == 0 && book.version() == 0 && book.json() == "[]");
  book.put("QPIRI", "230.0 21.7");
  CHECK(!book.empty() && book.size() == 1 && book.version() == 1);
  book.put("QID", "9293");
  CHECK(book.size() == 2 && book.version() == 2);
  // the same answer again changes nothing
  book.put("QPIRI", "230.0 21.7");
  CHECK(book.size() == 2 && book.version() == 2);
  // a longer answer to the first question: the second keeps its place and its text
  book.put("QPIRI", "230.0 21.7 and a good deal more");
  CHECK(book.size() == 2 && book.version() == 3);
  std::string json = book.json();
  CHECK(has(json, "{\"ask\":\"QPIRI\",\"answer\":\"230.0 21.7 and a good deal more\"}") && has(json, "{\"ask\":\"QID\",\"answer\":\"9293\"}"));
  CHECK(json.find("QPIRI") < json.find("QID"));
  // a shorter one: the second still reads right
  book.put("QPIRI", "x");
  json = book.json();
  CHECK(has(json, "{\"ask\":\"QPIRI\",\"answer\":\"x\"}") && has(json, "{\"ask\":\"QID\",\"answer\":\"9293\"}") && book.version() == 4);
  // a third and a change of the last
  book.put("QMOD", "B");
  book.put("QMOD", "L");
  book.put("QID", "9");
  json = book.json();
  CHECK(has(json, "\"answer\":\"9\"}") && has(json, "{\"ask\":\"QMOD\",\"answer\":\"L\"}") && book.size() == 3);

  // only printable text and line breaks are kept, and no more than kMostText characters of it
  ReplyBook text;
  text.put("raw", std::string("a\x01" "b\tc\nd\x7f" "e") + std::string(1, static_cast<char>(0xC3)));
  CHECK(has(text.json(), "\"answer\":\"abc\\nde\""));
  text.put("long", std::string(ReplyBook::kMostText + 300, 'z'));
  const std::string long_json = text.json();
  CHECK(has(long_json, std::string("\"answer\":\"") + std::string(ReplyBook::kMostText, 'z') + "\"") && !has(long_json, std::string(ReplyBook::kMostText + 1, 'z')));
  text.put("empty", "");
  CHECK(has(text.json(), "{\"ask\":\"empty\",\"answer\":\"\"}"));

  // the book is bounded: the answers beyond the limit are not kept, but those that are in it can still change
  ReplyBook full;
  for (std::size_t i = 0; i < ReplyBook::kMost + 5; ++i) full.put("ask" + std::to_string(i), "answer " + std::to_string(i));
  CHECK(full.size() == ReplyBook::kMost);
  const std::uint32_t before = full.version();
  full.put("ask" + std::to_string(ReplyBook::kMost + 1), "late");
  CHECK(full.size() == ReplyBook::kMost && full.version() == before && !has(full.json(), "late"));
  full.put("ask0", "changed");
  CHECK(full.version() == before + 1 && has(full.json(), "{\"ask\":\"ask0\",\"answer\":\"changed\"}") && has(full.json(), "{\"ask\":\"ask31\",\"answer\":\"answer 31\"}"));
  // an answer may be given more room than the usual one, never more than kMostLong, and has() tells whether a question was answered
  ReplyBook room;
  room.put("pwrsys", std::string(ReplyBook::kMostLong + 200, 'q'), ReplyBook::kMostLong + 200);
  CHECK(has(room.json(), std::string(ReplyBook::kMostLong, 'q')) && !has(room.json(), std::string(ReplyBook::kMostLong + 1, 'q')));
  room.put("short", std::string(ReplyBook::kMostText + 50, 'r'), 10);
  CHECK(has(room.json(), std::string("\"answer\":\"") + std::string(10, 'r') + "\"") && !has(room.json(), std::string(11, 'r')));
  CHECK(room.has("pwrsys") && room.has("short") && !room.has("other") && !ReplyBook().has("pwrsys"));
  FINISH("test_reply_book");
}
