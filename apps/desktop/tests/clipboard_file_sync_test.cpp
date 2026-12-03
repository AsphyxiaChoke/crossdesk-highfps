#include "clipboard_file_transfer.h"

#include <atomic>
#include <fstream>
#include <iostream>
#include <iterator>

namespace {

using crossdesk::ClipboardFilePromise;
using crossdesk::ClipboardFileTransfer;
using namespace std::chrono_literals;

bool Check(bool value, const char* message) {
  if (!value) std::cerr << message << '\n';
  return value;
}

std::string FileOffer(char token) {
  return std::string{8, token, 0, 0, 0} + R"([{"id":1,"name":"sample.txt","size":12}])";
}

bool CheckRevocation(std::atomic<bool>& sync_enabled, bool published) {
  constexpr uint32_t token = 7;
  std::mutex mutex;
  std::condition_variable changed;
  std::shared_ptr<ClipboardFilePromise> offer;
  bool rejected = false;
  int ready = 0;
  int native_requests = 0;
  sync_enabled = true;
  ClipboardFileTransfer transfer(
      [&](const std::string& packet) {
        std::lock_guard lock(mutex);
        if (packet == std::string{6, 7, 0, 0, 0}) rejected = true;
        if (packet.front() == 2) ++ready;
        changed.notify_one();
        return true;
      }, [&]() -> std::optional<uint64_t> {
        if (!sync_enabled) return {};
        return 1;
      }, [&](std::shared_ptr<ClipboardFilePromise> incoming, uint64_t revision, uint32_t received) {
        if (revision != 1 || received != token) return;
        std::lock_guard lock(mutex);
        offer = std::move(incoming);
        changed.notify_one();
      }, {}, {}, [&] { return sync_enabled.load(); });
  const auto metadata = FileOffer(7);
  transfer.Receive(metadata.data(), metadata.size());
  {
    std::unique_lock lock(mutex);
    if (!Check(changed.wait_for(lock, 5s, [&] { return bool(offer); }), "未收到文件剪贴板元数据"))
      return false;
  }
  if (published) {
    // 原生延迟粘贴对象仍可能被目标程序持有，即使已从系统剪贴板撤回。
    offer->SetRequest([&] {
      ++native_requests;
      if (!transfer.Paste(token)) offer->Cancel();
    });
  }
  bool ok = Check(transfer.CanUseOffer(token) && offer->valid() && offer->entries().size() == 1,
                  "关闭前应已有可发布或可粘贴的文件项");
  sync_enabled = false;
  transfer.SetSyncEnabled(false);
  ok &= Check(!transfer.CanUseOffer(token) && !transfer.Paste(token),
              "开关关闭后必须立刻拒绝发布和新的粘贴请求");
  ok &= Check(!transfer.Current(token) && !offer->valid() && !offer->Request() && native_requests == 0,
              published ? "已发布的延迟对象必须失效" : "尚未发布的文件项必须失效");
  {
    std::unique_lock lock(mutex);
    ok &= Check(changed.wait_for(lock, 5s, [&] { return rejected; }), "开关关闭后仍须发送拒绝包");
  }
  transfer.Stop();
  return Check(ready == 0, "关闭同步后不应发送开始下载包") && ok;
}

bool CheckReadyCloseRace(bool send_first) {
  std::mutex mutex;
  std::condition_variable changed;
  std::shared_ptr<ClipboardFilePromise> offer;
  bool parked = false, resume = false, closing = false, closed = false, rejected = false;
  int ready = 0, ready_after_close = 0;
  const auto park_worker = [&](std::unique_lock<std::mutex>& lock) {
    parked = true;
    changed.notify_all();
    changed.wait_for(lock, 5s, [&] { return resume; });
  };
  ClipboardFileTransfer transfer(
      [&](const std::string& packet) {
        std::unique_lock lock(mutex);
        if (packet.front() == 2) {
          if (send_first) park_worker(lock);
          ++ready;
          if (closed) ++ready_after_close;
        }
        if (packet.front() == 6) rejected = true;
        changed.notify_all();
        return true;
      }, [] { return std::optional<uint64_t>{1}; },
      [&](auto incoming, uint64_t, uint32_t) {
        std::lock_guard lock(mutex);
        offer = std::move(incoming);
        changed.notify_all();
      }, {}, [&](const auto& progress) {
        if (!send_first && progress.status == crossdesk::file_transfer::ReceiveStatus::Receiving) {
          std::unique_lock lock(mutex);
          park_worker(lock);
        }
      });
  const auto metadata = FileOffer(7);
  transfer.Receive(metadata.data(), metadata.size());
  {
    std::unique_lock lock(mutex);
    if (!Check(changed.wait_for(lock, 5s, [&] { return bool(offer); }), "未收到竞态测试文件项")) return false;
  }
  if (!Check(transfer.Paste(7), "竞态测试应成功排队粘贴")) return false;
  {
    std::unique_lock lock(mutex);
    if (!Check(changed.wait_for(lock, 5s, [&] { return parked; }), "未到达指定的发包边界")) return false;
  }
  std::thread close([&] {
    {
      std::lock_guard lock(mutex);
      closing = true;
      changed.notify_all();
    }
    transfer.SetSyncEnabled(false);
    {
      std::lock_guard lock(mutex);
      closed = true;
      changed.notify_all();
    }
  });
  bool ok;
  {
    std::unique_lock lock(mutex);
    ok = Check(changed.wait_for(lock, 5s, [&] { return closing; }), "关闭线程未开始");
    if (send_first) {
      ok &= Check(!changed.wait_for(lock, 100ms, [&] { return closed; }),
                  "最后一次门禁已通过时，关闭须等 Ready 提交完成");
    } else {
      ok &= Check(changed.wait_for(lock, 5s, [&] { return closed; }), "准备目录不能阻塞关闭");
    }
  }
  // 在准备线程恢复前重新开启，关闭前取出的工作仍然必须作废。
  if (!send_first && ok) transfer.SetSyncEnabled(true);
  {
    std::unique_lock lock(mutex);
    resume = true;
    changed.notify_all();
    ok &= Check(changed.wait_for(lock, 5s, [&] { return rejected; }), "遗留入站项需要 Reject");
  }
  close.join();
  transfer.Stop();
  return Check(!offer->valid() && ready == (send_first ? 1 : 0) && ready_after_close == 0,
               "关闭完成后旧文件项不能发 Ready") && ok;
}

bool CheckOutgoingRevocation() {
  namespace fs = std::filesystem;
  ClipboardFilePromise::Files temp;
  temp.directory = fs::temp_directory_path() / ("crossdesk-file-offer-test-" +
      std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  if (!Check(fs::create_directory(temp.directory), "未创建发送测试目录")) return false;
  const auto source = temp.directory / "source.txt";
  { std::ofstream output(source); output << "clipboard file"; }
  const auto utf8 = source.u8string();
  const std::string path(utf8.begin(), utf8.end());
  std::mutex mutex;
  std::condition_variable changed;
  std::string reply;
  int offers = 0, chunks = 0;
  bool cancelled = false, rejected = false;
  ClipboardFileTransfer transfer(
      [&](const std::string& packet) {
        std::lock_guard lock(mutex);
        if (packet.front() == 8) {
          ++offers;
          if (reply.empty()) { reply = packet.substr(0, 5); reply.front() = 2; }
        }
        if (packet.front() == 3) ++chunks;
        if (packet.front() == 5 && packet.substr(1) == reply.substr(1)) cancelled = true;
        if (packet == std::string{6, 7, 0, 0, 0}) rejected = true;
        changed.notify_all();
        return true;
      }, [] { return std::optional<uint64_t>{}; }, [](auto, uint64_t, uint32_t) {});
  transfer.Copy({path});
  std::string ready;
  {
    std::unique_lock lock(mutex);
    if (!Check(changed.wait_for(lock, 5s, [&] { return !reply.empty(); }), "本端复制没有发布 Offer")) return false;
    ready = reply;
  }
  transfer.SetSyncEnabled(false);
  transfer.Copy({path});
  transfer.Receive(ready.data(), ready.size());
  const auto metadata = FileOffer(7);
  transfer.Receive(metadata.data(), metadata.size());
  bool ok;
  {
    std::unique_lock lock(mutex);
    ok = Check(changed.wait_for(lock, 5s, [&] { return cancelled && rejected; }),
               "关闭后仍须取消已发布的发送项并拒绝入站 Offer");
  }
  transfer.SetSyncEnabled(true);
  transfer.Receive(ready.data(), ready.size());
  transfer.Copy({path});
  {
    std::unique_lock lock(mutex);
    ok &= Check(changed.wait_for(lock, 5s, [&] { return offers == 2; }), "重新开启后应接受新的文件复制");
  }
  transfer.Stop();
  return Check(offers == 2 && chunks == 0, "关闭时及重开后收到旧 Ready 都不得发送文件块") && ok;
}

bool CheckRegularTransfer() {
  namespace fs = std::filesystem;
  using namespace crossdesk;
  using file_transfer::Session;
  ClipboardFilePromise::Files temp;
  const auto path = fs::temp_directory_path() /
      ("crossdesk-file-sync-test-" + std::to_string(Session::Clock::now().time_since_epoch().count()));
  if (!Check(fs::create_directory(path), "未创建测试目录")) return false;
  temp.directory = path;
  const auto source = path / "source.txt";
  const auto destination = path / "receive";
  fs::create_directory(destination);
  constexpr auto payload = "ordinary file-manager transfer";
  { std::ofstream output(source, std::ios::binary); output << payload; }

  // 文件管理器走普通文件流及其 ACK，独立于剪贴板的延迟对象。
  Session* sender = nullptr;
  Session receive([&](const char* stream, const char* data, size_t size) {
    if (std::string_view(stream) != kFileFeedbackStream) return -1;
    sender->Ack(data, size);
    return 0;
  }, {});
  Session send([&](const char* stream, const char* data, size_t size) {
    if (std::string_view(stream) != kFileStream) return -1;
    return receive.Receive(data, size) ? 0 : -1;
  }, {});
  sender = &send;
  const auto id = Session::NextFileId();
  if (!receive.ReserveDirectory(id, destination) ||
      !send.Start(source, "download.txt", Session::Clock::now(), id)) return false;
  send.PumpBurst();
  std::ifstream actual(destination / "download.txt", std::ios::binary);
  return Check(send.Snapshot().status == file_transfer::Status::Completed &&
                   std::string(std::istreambuf_iterator<char>(actual), {}) == payload,
               "禁用剪贴板时，文件管理器仍须完成独立文件传输");
}

}  // namespace

int main() {
  std::atomic<bool> sync_enabled{true};
  bool ok = CheckRevocation(sync_enabled, false);
  ok &= CheckRevocation(sync_enabled, true);
  ok &= CheckReadyCloseRace(false);
  ok &= CheckReadyCloseRace(true);
  ok &= CheckOutgoingRevocation();
  ok &= !sync_enabled && CheckRegularTransfer();
  return ok ? 0 : 1;
}
