#pragma once
#include <WeaselIPCData.h>
#include <windows.h>
#include <map>
#include <memory>
#include <string>

namespace weasel {
class Deserializer;

// 解析server回應文本
struct ResponseParser {
  std::map<std::wstring, std::shared_ptr<Deserializer> > deserializers;

  std::wstring* p_commit;
  Context* p_context;
  Status* p_status;
  Config* p_config;
  UIStyle* p_style;

  ResponseParser(std::wstring* commit,
                 Context* context = 0,
                 Status* status = 0,
                 Config* config = 0,
                 UIStyle* style = 0);

  // 重載函數調用運算符, 以扮做ResponseHandler
  bool operator()(LPWSTR buffer, UINT length);

  // 處理一行回應文本
  void Feed(const std::wstring& line);
};

// DaoHui: the answer to a client's last request, copied right after it, for
// an edit session that may be granted later (WeaselTSF::_UpdateComposition):
// by then later requests (the key's release, the caret position, a focus
// change) have written over the client's buffer, and up to 0.17.4.21 the
// session read what they had left there and lost the key's answer.
struct ResponseCopy {
  bool ok = false;    // GetResponseData's result (false after a timeout)
  std::wstring text;  // the buffer as GetResponseData handed it over

  template <typename Client>
  static ResponseCopy Take(Client& client) {
    ResponseCopy copy;
    copy.ok = client.GetResponseData([&copy](LPWSTR buffer, DWORD length) {
      copy.text.assign(buffer, length);
      return true;
    });
    return copy;
  }

  // What GetResponseData(std::ref(parser)) gave when the copy was taken.
  bool Parse(ResponseParser& parser) {
    return ok && !text.empty() &&
           parser(&text[0], static_cast<UINT>(text.size()));
  }
};

}  // namespace weasel
