// bsnes-hd's bsnes/sfc/ppu-fast/background.cpp (GPLv3), changed for the wide picture of this app: see wide.h.
auto PPU::Line::renderBackground(PPU::IO::Background& self, uint8 source) -> void {
  if(!self.aboveEnable && !self.belowEnable) return;
  if(self.tileMode == TileMode::Mode7) return renderMode7(self, source);
  if(self.tileMode == TileMode::Inactive) return;

  //ark_wide: the first two backgrounds go on at the sides, by the place they show or repeating themselves.
  //The others are written over the picture: as they are, in the middle.
  const bool ground = source == Source::BG1 || source == Source::BG2;
  const int ws = ground ? (int)ppufast.widescreen() : 0;
  const int moved = !ground && io.bgMode != 7 ? ark_wide::now.shift : 0;
  const bool placed = ws && io.bgMode == 1 && ark_wide::now.layer[source == Source::BG2] >= 0;

  bool windowAbove[1024];
  bool windowBelow[1024];
  renderWindow(self.window, self.window.aboveEnable, windowAbove,
               ppufast.widescreen(), ppufast.strwin());
  renderWindow(self.window, self.window.belowEnable, windowBelow,
               ppufast.widescreen(), ppufast.strwin());

  bool hires = io.bgMode == 5 || io.bgMode == 6;
  bool offsetPerTileMode = io.bgMode == 2 || io.bgMode == 4 || io.bgMode == 6;
  bool directColorMode = io.col.directColor && source == Source::BG1 && (io.bgMode == 3 || io.bgMode == 4);
  uint colorShift = 3 + self.tileMode;
  int width = 256 << hires;

  uint tileHeight = 3 + self.tileSize;
  uint tileWidth = !hires ? tileHeight : 4;
  uint tileMask = 0x0fff >> self.tileMode;
  uint tiledataIndex = self.tiledataAddress >> 3 + self.tileMode;

  uint paletteBase = io.bgMode == 0 ? source << 5 : 0;
  uint paletteShift = 2 << self.tileMode;

  uint hscroll = self.hoffset;
  uint vscroll = self.voffset;
  uint hmask = (width << self.tileSize << !!(self.screenSize & 1)) - 1;
  uint vmask = (width << self.tileSize << !!(self.screenSize & 2)) - 1;

  uint y = this->y;
  if(self.mosaicEnable) y -= io.mosaic.size - io.mosaic.counter;
  if(hires) {
    hscroll <<= 1;
    if(io.interlace) {
      y = y << 1 | field();
      if(self.mosaicEnable) y -= io.mosaic.size - io.mosaic.counter + field();
    }
  }

  //ark_wide: painted again, at so many points for each one
  const int fine = ppufast.hdScale();
  const auto* fresco = source != Source::BG4 && fine > 1 && !hires && !offsetPerTileMode && !directColorMode ? ark_wide::fresco(source - Source::BG1 + 1) : nullptr;
  const uint light = io.displayBrightness == 15 ? 256 : io.displayBrightness * 17;

  uint mosaicCounter = 1;
  uint mosaicPalette = 0;
  uint8 mosaicPriority = 0;
  uint16 mosaicColor = 0;

  ark_wide::Letters* const said = source == Source::BG3 && ark_wide::letters.on ? &ark_wide::letters : nullptr;  //ark_wide
  auto luma = ppu.lightTable[io.displayBrightness];
  //ark_wide: one point for each one of the console needs none of the rest that plotAbove does
  const bool simple = ppufast.hd() && ppufast.hdScale() == 1 && !hires && !ppufast.hires() && !ppufast.interlace();
  const int margin = ppufast.widescreen();
  int x = 0 - (hscroll & 7) - (ws + 7 & ~7);
  while(x < (width + ws)) {
    uint hoffset = x + hscroll;
    uint voffset = y + vscroll;
    if(offsetPerTileMode) {
      uint validBit = 0x2000 << source;
      uint offsetX = x + (hscroll & 7);
      if(offsetX >= 8) {  //first column is exempt
        uint hlookup = getTile(io.bg3, (offsetX - 8) + (io.bg3.hoffset & ~7), io.bg3.voffset + 0);
        if(io.bgMode == 4) {
          if(hlookup & validBit) {
            if(!(hlookup & 0x8000)) {
              hoffset = offsetX + (hlookup & ~7);
            } else {
              voffset = y + hlookup;
            }
          }
        } else {
          uint vlookup = getTile(io.bg3, (offsetX - 8) + (io.bg3.hoffset & ~7), io.bg3.voffset + 8);
          if(hlookup & validBit) {
            hoffset = offsetX + (hlookup & ~7);
          }
          if(vlookup & validBit) {
            voffset = y + vlookup;
          }
        }
      }
    }
    hoffset &= hmask;
    voffset &= vmask;

    uint tileNumber = placed && (x < 8 || x >= 240)
      ? ark_wide::word(source == Source::BG2, self.hoffset, self.voffset, x, (int)y) : getTile(self, hoffset, voffset);
    if(source == Source::BG3 && ark_wide::marks.on && ark_wide::marks.cell[(voffset >> 3 & 31) << 5 | (hoffset >> 3 & 31)]) {  //ark_wide
      x += 8;
      continue;
    }
    if(ground && ark_wide::things.layer == (source == Source::BG2) && ark_wide::things.cell[(voffset >> 3 & 31) << 5 | (hoffset >> 3 & 31)]) {  //ark_wide
      x += 8;
      continue;
    }
    uint32_t* apart = nullptr;  //ark_wide: the window with what somebody says goes to its own picture
    if(said) {
      const int c = (int)(hoffset >> 3 & 31) - said->column, r = (int)(voffset >> 3 & 31) - said->row;
      if(c >= 0 && r >= 0 && c < said->columns && r < said->rows && (!said->plain || ark_wide::letter(tileNumber))) {
        apart = said->point + (r * 8 + (voffset & 7)) * ark_wide::Letters::kW + c * 8;
      } else if(said->crumbs && ark_wide::letter(tileNumber)) {
        x += 8;
        continue;
      }
    }
    if(fresco && fresco->at[(voffset >> 3 & 127) << 7 | (hoffset >> 3 & 127)]) {  //ark_wide
      const uint8 priority = self.priority[bool(tileNumber & 0x2000)];
      const int row = (256 + 2 * margin) * fine;
      for(uint tileX = 0; tileX < 8; tileX++, x++) {
        if(x < -ws || x >= width + ws) continue;
        const bool doAbove = self.aboveEnable && !windowAbove[ppufast.winXad(x, false)], doBelow = self.belowEnable && !windowBelow[ppufast.winXad(x, true)];
        if(!doAbove && !doBelow) continue;
        for(int ys = 0; ys < fine; ys++) for(int xs = 0; xs < fine; xs++) {
          const uint32 p = fresco->point(((hoffset & ~7) + (hoffset + tileX & 7)) * 4 + (xs * 4 + 2) / fine, voffset * 4 + (ys * 4 + 2) / fine, 0);
          if(!(p >> 24)) continue;
          const int at = ys * row + (x + margin) * fine + xs;
          const Pixel one{source, priority, (p & 0xff00ff) * light >> 8 & 0xff00ff | (p & 0x00ff00) * light >> 8 & 0x00ff00};
          if(doAbove && priority > above[at].priority) above[at] = one;
          if(doBelow && priority > below[at].priority) below[at] = one;
        }
      }
      continue;
    }
    uint mirrorY = tileNumber & 0x8000 ? 7 : 0;
    uint mirrorX = tileNumber & 0x4000 ? 7 : 0;
    uint8 tilePriority = self.priority[bool(tileNumber & 0x2000)];
    uint paletteNumber = tileNumber >> 10 & 7;
    uint paletteIndex = paletteBase + (paletteNumber << paletteShift) & 0xff;

    if(tileWidth  == 4 && (bool(hoffset & 8) ^ bool(mirrorX))) tileNumber +=  1;
    if(tileHeight == 4 && (bool(voffset & 8) ^ bool(mirrorY))) tileNumber += 16;
    tileNumber = (tileNumber & 0x03ff) + tiledataIndex & tileMask;

    uint16 address;
    address = ppu.vramExt((tileNumber << colorShift) + (voffset & 7 ^ mirrorY)) /*& 0x7fff*/;

    uint64 data;
    data  = (uint64)ppu.vram[address +  0] <<  0;
    data |= (uint64)ppu.vram[address +  8] << 16;
    data |= (uint64)ppu.vram[address + 16] << 32;
    data |= (uint64)ppu.vram[address + 24] << 48;

    for(uint tileX = 0; tileX < 8; tileX++, x++) {
      if(x < -ws || x >= width + ws) continue;   //if(x & width) continue;  //x < 0 || x >= width
      if(--mosaicCounter == 0) {
        uint color, shift = mirrorX ? tileX : 7 - tileX;
      /*if(self.tileMode >= TileMode::BPP2)*/ {
          color  = data >> shift +  0 &   1;
          color += data >> shift +  7 &   2;
        }
        if(self.tileMode >= TileMode::BPP4) {
          color += data >> shift + 14 &   4;
          color += data >> shift + 21 &   8;
        }
        if(self.tileMode >= TileMode::BPP8) {
          color += data >> shift + 28 &  16;
          color += data >> shift + 35 &  32;
          color += data >> shift + 42 &  64;
          color += data >> shift + 49 & 128;
        }

        mosaicCounter = self.mosaicEnable ? io.mosaic.size : 1;
        mosaicPalette = color;
        mosaicPriority = tilePriority;
        if(directColorMode) {
          mosaicColor = directColor(paletteNumber, mosaicPalette);
        } else {
          mosaicColor = cgram[paletteIndex + mosaicPalette];
        }
      }
      if(!mosaicPalette) continue;
      if(apart) {
        if(!windowAbove[ppufast.winXad(x, false)]) apart[tileX] = luma[mosaicColor] & 0xffffff | 0xff000000;
        continue;
      }
      if(!ground && ppufast.widescreen() && (x < 8 || x >= 248 || this->y >= 224)) continue;  //the black edge of the 4:3 picture

      uint32 mctc = luma[mosaicColor];

      if(simple) {
        const int at = x + moved + margin;
        if(self.aboveEnable && !windowAbove[ppufast.winXad(x, false)] && mosaicPriority > above[at].priority) above[at] = {source, mosaicPriority, mctc};
        if(self.belowEnable && !windowBelow[ppufast.winXad(x, true)] && mosaicPriority > below[at].priority) below[at] = {source, mosaicPriority, mctc};
      } else if(!hires) {
        if(ppufast.hires() && ppufast.hd()) {
          // In hires mode non-hires backgrounds seem to be rendered on every second pixel (see water in Kirby)
          if(self.aboveEnable && !windowAbove[ppufast.winXad(x, false)]) plotHD(above, x, source, mosaicPriority, mctc, true, true);
          if(self.aboveEnable && !windowAbove[ppufast.winXad(x, false)]) plotHD(below, x, source, mosaicPriority, mctc, true, true);
          // So we force low priority for half of every pixel
          if(self.aboveEnable && !windowAbove[ppufast.winXad(x, false)]) plotHD(above, x, source, self.priority[0], mctc, true, false);
          if(self.aboveEnable && !windowAbove[ppufast.winXad(x, false)]) plotHD(below, x, source, self.priority[0], mctc, true, false);
        } else {
          if(self.aboveEnable && !windowAbove[ppufast.winXad(x, false)]) plotAbove(x + moved, source, mosaicPriority, mctc);
          if(self.belowEnable && !windowBelow[ppufast.winXad(x, true)]) plotBelow(x + moved, source, mosaicPriority, mctc);
        }
      } else {
        int X = x / 2;
        if(!ppufast.hd()) {
          if(x & 1) {
            if(self.aboveEnable && !windowAbove[ppufast.winXad(X, false)]) plotAbove(X, source, mosaicPriority, mctc);
          } else {
            if(self.belowEnable && !windowBelow[ppufast.winXad(X, true)]) plotBelow(X, source, mosaicPriority, mctc);
          }
        } else {
          if(self.aboveEnable && !windowAbove[ppufast.winXad(X, false)]) plotHD(above, X, source, mosaicPriority, mctc, true, x & 1);
          if(self.belowEnable && !windowBelow[ppufast.winXad(X, true)]) plotHD(below, X, source, mosaicPriority, mctc, true, x & 1);
        }
      }
    }
  }
}

auto PPU::Line::getTile(PPU::IO::Background& self, uint hoffset, uint voffset) -> uint {
  bool hires = io.bgMode == 5 || io.bgMode == 6;
  uint tileHeight = 3 + self.tileSize;
  uint tileWidth = !hires ? tileHeight : 4;
  uint screenX = self.screenSize & 1 ? 32 << 5 : 0;
  uint screenY = self.screenSize & 2 ? 32 << 5 + (self.screenSize & 1) : 0;
  uint tileX = hoffset >> tileWidth;
  uint tileY = voffset >> tileHeight;
  uint offset = (tileY & 0x1f) << 5 | (tileX & 0x1f);
  if(tileX & 0x20) offset += screenX;
  if(tileY & 0x20) offset += screenY;
  return ppu.vram[ppu.vramExt(self.screenAddress + offset) /*& 0x7fff*/];
}
