#include "stdafx.h"
#include "WeaselTSF.h"
#include "CandidateList.h"
#include "ResponseParser.h"

// (Not asked for since 0.17.4.22: _UpdateComposition asks for a
// CUpdateCompositionEditSession. This reads the client's buffer as it is now.)
STDAPI WeaselTSF::DoEditSession(TfEditCookie ec) {
  weasel::ResponseCopy answer = weasel::ResponseCopy::Take(m_client);
  return _ApplyResponse(ec, answer);
}

// DaoHui: `answer` was copied when the session was asked for
// (_UpdateComposition). An application may grant the session later than at
// once (TF_S_ASYNC; Word 365, upstream #1155), after the text service has
// sent the key's release, the caret position or a focus change: up to
// 0.17.4.21 the session read the client's buffer when it ran, whatever those
// had left there, and the key's commit was lost (test\TestIpcConcurrency).
// Granted at once (most applications), it reads what it read before.
HRESULT WeaselTSF::_ApplyResponse(TfEditCookie ec,
                                  weasel::ResponseCopy& answer) {
  // get commit string from server
  std::wstring commit;
  weasel::Config config;
  auto context = std::make_shared<weasel::Context>();
  weasel::ResponseParser parser(&commit, context.get(), &_status, &config,
                                &_cand->style());

  bool ok = answer.Parse(parser);

  _UpdateLanguageBar(_status);

  if (ok) {
    if (!commit.empty()) {
      // For auto-selecting, commit and preedit can both exist.
      // Commit and close the original composition first.
      if (!_IsComposing()) {
        _StartComposition(_pEditSessionContext,
                          _fCUASWorkaroundEnabled && !config.inline_preedit);
      }
      _InsertText(_pEditSessionContext, commit);
      _EndComposition(_pEditSessionContext, false);
      _committed = TRUE;
    } else {
      _committed = FALSE;
    }
    // Rime can be composing with nothing to show inline: right after a
    // commit, while only the next-word bubble is up. No composition is
    // opened for that: an empty one in a browser could later be cleared
    // over the text just committed, and keys Rime passes on (Enter) would
    // reach the page in the middle of a composition.
    const bool wantComposition =
        _status.composing &&
        !(config.inline_preedit && context->preedit.str.empty());
    if (wantComposition && !_IsComposing()) {
      _StartComposition(_pEditSessionContext,
                        _fCUASWorkaroundEnabled && !config.inline_preedit);
    } else if (!wantComposition && _IsComposing()) {
      _EndComposition(_pEditSessionContext, true);
    }
    // (Not "&& _IsComposing()": for the first key the composition is still
    // being started, and the flag has to be right when the focus leaves
    // after that one key.)
    _inlinePreedit = config.inline_preedit;
    if (wantComposition && _IsComposing() && config.inline_preedit) {
      _ShowInlinePreedit(_pEditSessionContext, context);
    }
    _UpdateCompositionWindow(_pEditSessionContext);
  }

  // A paste key held back for this response (KeyEventSink.cpp) follows the
  // text committed for it: once the composition that text went into has
  // ended (_FinalizeComposition), or now if nothing was committed or the end
  // has already run.
  if (_pasteHold == PasteHold::AwaitResponse) {
    if (!commit.empty() && _pEndingComposition != nullptr)
      _pasteHold = PasteHold::AwaitEnd;
    else
      _ReplayPasteKey(commit.empty() ? L"nothing committed" : L"committed");
  }

  _UpdateUI(*context, _status);

  return TRUE;
}
