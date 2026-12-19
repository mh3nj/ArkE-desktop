#pragma once
// Gift card renderer. Moved here from the removed legacy dialog code.

namespace arke_win {

inline std::unique_ptr<Gdiplus::Bitmap> renderGiftBitmap(const arke::Memory& mem, const arke::VaultStore& store,
                                                         const std::wstring& recipient, const std::wstring& message,
                                                         const std::string& style) {
  auto bmp = std::make_unique<Gdiplus::Bitmap>(960, 1200, PixelFormat32bppARGB);
  Gdiplus::Graphics g(bmp.get());
  g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);

  auto t = store.activeTheme();
  Gdiplus::Color bg = toGpColor(t.bg), bg2 = toGpColor(t.bg2), fg = toGpColor(t.fg),
                 muted = toGpColor(t.fgMuted), accent = toGpColor(t.accent), line = toGpColor(t.line);
  if (style == "dark") {
    bg = Gdiplus::Color(255, 17, 16, 20); bg2 = Gdiplus::Color(255, 27, 25, 32);
    fg = Gdiplus::Color(255, 244, 242, 247); muted = Gdiplus::Color(255, 154, 149, 166);
    line = Gdiplus::Color(255, 47, 43, 56);
  } else if (style == "light") {
    bg = Gdiplus::Color(255, 245, 241, 234); bg2 = Gdiplus::Color(255, 234, 227, 216);
    fg = Gdiplus::Color(255, 24, 21, 18); muted = Gdiplus::Color(255, 109, 101, 91);
    line = Gdiplus::Color(255, 207, 197, 183);
  }

  g.Clear(bg);
  Gdiplus::SolidBrush cardBr(bg2);
  Gdiplus::Pen linePen(line, 2.0f);
  g.FillRectangle(&cardBr, 36, 36, 888, 1128);
  g.DrawRectangle(&linePen, 36, 36, 888, 1128);

  Gdiplus::FontFamily ff(L"Consolas");
  Gdiplus::Font fHdr(&ff, 18, Gdiplus::FontStyleBold, Gdiplus::UnitPixel);
  Gdiplus::Font fStory(&ff, 22, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);
  Gdiplus::Font fMeta(&ff, 16, Gdiplus::FontStyleRegular, Gdiplus::UnitPixel);

  Gdiplus::SolidBrush accBr(accent), fgBr(fg), mutBr(muted);
  std::wstring hdrTxt = toWide(arke::tr(store.language(), "gift.memoryGift"));
  g.DrawString(hdrTxt.c_str(), -1, &fHdr, Gdiplus::PointF(72, 68), &accBr);

  std::wstring photoW = store.resolveMediaPath(mem.photoPath).wstring();
  Gdiplus::Image photo(photoW.c_str());
  Gdiplus::SolidBrush phBg(bg);
  g.FillRectangle(&phBg, 72, 124, 816, 520);
  g.DrawRectangle(&linePen, 72, 124, 816, 520);
  if (photo.GetLastStatus() == Gdiplus::Ok && photo.GetWidth() > 0 && photo.GetHeight() > 0) {
    float sx = 816.0f / photo.GetWidth();
    float sy = 520.0f / photo.GetHeight();
    float sc = std::min(sx, sy);
    float dw = photo.GetWidth() * sc;
    float dh = photo.GetHeight() * sc;
    g.DrawImage(&photo, 72.0f + (816.0f - dw) * 0.5f, 124.0f + (520.0f - dh) * 0.5f, dw, dh);
  }

  std::wstring storyW = toWide(arke::storyToPlain(mem.story));
  Gdiplus::RectF sRc(72, 674, 816, 180);
  g.DrawString(storyW.c_str(), -1, &fStory, sRc, nullptr, &fgBr);

  if (!recipient.empty()) {
    std::wstring toLine = toWide(arke::tr(store.language(), "gift.to") + ": ") + recipient;
    g.DrawString(toLine.c_str(), -1, &fHdr, Gdiplus::PointF(72, 874), &accBr);
  }
  Gdiplus::RectF mRc(72, 916, 816, 130);
  g.DrawString(message.c_str(), -1, &fMeta, mRc, nullptr, &mutBr);

  std::wstring footW = toWide(arke::tr(store.language(), "gift.footer"));
  g.DrawString(footW.c_str(), -1, &fMeta, Gdiplus::PointF(72, 1096), &mutBr);
  return bmp;
}

} // namespace arke_win
