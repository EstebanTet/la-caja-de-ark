// bsnes-hd's bsnes/sfc/ppu-fast/object.cpp (GPLv3), changed for the wide picture of this app: see wide.h.
static bool gathering = false;  //ark_wide: the lines only say which sprites they have

auto PPU::Line::renderObject(PPU::IO::Object& self) -> void {
  if(!self.aboveEnable && !self.belowEnable) return;
  if(ppufast.wsobj() == 2) return;

  uint wsobj = ppufast.wsOverride() ? 3 : ppufast.wsobj();

  bool windowAbove[1024];
  bool windowBelow[1024];
  renderWindow(self.window, self.window.aboveEnable, windowAbove,
               ppufast.widescreen(), ppufast.strwin());
  renderWindow(self.window, self.window.belowEnable, windowBelow,
               ppufast.widescreen(), ppufast.strwin());

  const int fine = ppufast.hdScale();
  if(ark_wide::figures.on && !gathering) {  //ark_wide: already made, with cleaner edges
    const auto& f = ark_wide::figures;
    const int margin = ppufast.widescreen(), wide = (256 + 2 * margin) * fine;
    for(int ys = 0; ys < fine; ys++) {
      const uint32* line = f.big.data() + (size_t)(y * 4 + (ys * 4 + 2) / fine) * f.kW * 4;
      for(int xc = -margin; xc < 256 + margin; xc++) {
        const bool doAbove = self.aboveEnable && !windowAbove[ppufast.winXad(xc, false)], doBelow = self.belowEnable && !windowBelow[ppufast.winXad(xc, true)];
        if(!doAbove && !doBelow) continue;
        for(int xs = 0; xs < fine; xs++) {
          const uint32 p = line[(xc & 511) * 4 + (xs * 4 + 2) / fine];
          if(!(p >> 24)) continue;
          const int of = (p >> 24) - 1, ox = xc + of % 3 - 1 & 511, oy = (int)y + of / 3 - 1;
          const Pixel one{uint8(f.color[oy][ox] < 192 ? Source::OBJ1 : Source::OBJ2), f.priority[oy][ox], p & 0xffffff | (uint32)f.over[oy][ox] << 24};
          const int at = ys * wide + (xc + margin) * fine + xs;
          if(doAbove && one.priority > above[at].priority) above[at] = one;
          if(doBelow && one.priority > below[at].priority) below[at] = one;
        }
      }
    }
    return;
  }

  uint itemCount = 0;
  uint tileCount = 0;
  uint8_t from[128];  //ark_wide: the sprite of each tile
  for(uint n : range(ppu.ItemLimit)) items[n].valid = false;
  for(uint n : range(ppu.TileLimit)) tiles[n].valid = false;

  for(uint n : range(128)) {
    ObjectItem item{true, uint8_t(self.first + n & 127)};
    const auto& object = ppu.objects[item.index];
    if(ark_wide::hits.sprite[item.index] || ark_wide::caption.sprite[item.index] || ark_wide::falls.sprite[item.index] || ark_wide::heading.sprite[item.index] || ark_wide::film.sprite[item.index] || ark_wide::loose.sprite[item.index] || ark_wide::spark.sprite[item.index] || ark_wide::carried.sprite[item.index] || ark_wide::price.sprite[item.index] || (ark_wide::slot.hidden && ark_wide::slot.sprite[item.index])) continue;  //ark_wide

    if(object.size == 0) {
      static const uint widths[]  = { 8,  8,  8, 16, 16, 32, 16, 16};
      static const uint heights[] = { 8,  8,  8, 16, 16, 32, 32, 32};
      item.width  = widths [self.baseSize];
      item.height = heights[self.baseSize];
      if(self.interlace && self.baseSize >= 6) item.height = 16;  //hardware quirk
    } else {
      static const uint widths[]  = {16, 32, 64, 32, 64, 64, 32, 32};
      static const uint heights[] = {16, 32, 64, 32, 64, 64, 64, 32};
      item.width  = widths [self.baseSize];
      item.height = heights[self.baseSize];
    }

    if((wsobj == 0 || wsobj == 3) && object.x > 256 && object.x + item.width - 1 < 512) continue;
    uint height = item.height >> self.interlace;
    if((y >= object.y && y < object.y + height)
    || (object.y + height >= 256 && y < (object.y + height & 255))
    ) {
      if(itemCount++ >= ppu.ItemLimit) break;
      items[itemCount - 1] = item;
    }
  }

  for(int n : reverse(range(ppu.ItemLimit))) {
    const auto& item = items[n];
    if(!item.valid) continue;

    const auto& object = ppu.objects[item.index];
    uint tileWidth = item.width >> 3;
    int x = (ark_wide::slot.sprite[item.index] ? ark_wide::slot.x[item.index] + ark_wide::now.shift : object.x + (item.index < ark_wide::now.overlay ? ark_wide::now.shift : 0));  //ark_wide
    int y = this->y - object.y & 0xff;
    if(self.interlace) y <<= 1;

    if(object.vflip) {
      if(item.width == item.height) {
        y = item.height - 1 - y;
      } else if(y < item.width) {
        y = item.width - 1 - y;
      } else {
        y = item.width + (item.width - 1) - (y - item.width);
      }
    }

    if(self.interlace) {
      y = !object.vflip ? y + field() : y - field();
    }

    x &= 511;
    y &= 255;

    uint16 tiledataAddress = self.tiledataAddress;
    if(object.nameselect) tiledataAddress += 1 + self.nameselect << 12;
    uint16 characterX =  (object.character & 15);
    uint16 characterY = ((object.character >> 4) + (y >> 3) & 15) << 4;

    for(uint tileX : range(tileWidth)) {
      uint objectX = x + (tileX << 3) & 511;
      //if(x != 256 && objectX >= 256 && objectX + 7 < 512) continue;

      ObjectTile tile{true};
      tile.x = objectX;
      tile.y = y;
      tile.priority = object.priority | (item.index < ark_wide::now.overlay) << 2;  //ark_wide
      tile.palette = 128 + (object.palette << 4);
      tile.hflip = object.hflip;

      uint mirrorX = !object.hflip ? tileX : tileWidth - 1 - tileX;
      uint address = tiledataAddress + ((characterY + (characterX + mirrorX & 15)) << 4);
      address = ppu.vramExt((address & 0xfff0 /*0x7ff0*/) + (y & 7));
      tile.data  = ppu.vram[address + 0] <<  0;
      tile.data |= ppu.vram[address + 8] << 16;

      if(tileCount++ >= ppu.TileLimit) break;
      tiles[tileCount - 1] = tile;
      from[tileCount - 1] = item.index;  //ark_wide
    }
  }

  ppu.io.obj.rangeOver |= itemCount > ppu.ItemLimit;
  ppu.io.obj.timeOver  |= tileCount > ppu.TileLimit;

  uint8_t palette[512] = {};//
  uint8_t priority[512] = {};//
  bool over[512] = {};  //ark_wide
  uint8_t before[512] = {};
  const int row = int(this->y) - 1;
  uint8_t heroes[ark_wide::kHeroes][512];  //only of those who are in this line
  for(int i : range(ark_wide::crowd)) {
    if(const auto& h = ark_wide::heroes[i]; h.on && row >= h.top && row < h.bottom) memset(heroes[i], 0, 512);
  }

  for(uint n : range(ppu.TileLimit)) {
    auto& tile = tiles[n];
    if(!tile.valid) continue;
    const uint one = ark_wide::owner[from[n]];  //ark_wide
    if(one && !(row >= ark_wide::heroes[one - 1].top && row < ark_wide::heroes[one - 1].bottom)) continue;

    uint tileX = tile.x;
    for(uint x : range(8)) {
      tileX &= 511;
      //if(tileX < 256) {
        uint color, shift = tile.hflip ? x : 7 - x;
        color  = tile.data >> shift +  0 & 1;
        color += tile.data >> shift +  7 & 2;
        color += tile.data >> shift + 14 & 4;
        color += tile.data >> shift + 21 & 8;
        if(color && one) {  //ark_wide: somebody else draws him
          heroes[one - 1][tileX] = tile.palette + color;
        } else if(color) {
          before[tileX] = from[n];
          palette[tileX] = tile.palette + color;
          priority[tileX] = self.priority[tile.priority & 3];
          over[tileX] = tile.priority >> 2 & 1;  //ark_wide
        }
      //}
      tileX++;
    }
  }

  auto luma = ppu.lightTable[io.displayBrightness];
  if(gathering) {  //ark_wide
    auto& f = ark_wide::figures;
    for(uint x : range(512)) {
      f.color[y][x] = priority[x] ? palette[x] : 0;
      f.priority[y][x] = priority[x];
      f.over[y][x] = over[x];
      f.shown[y][x] = luma[cgram[palette[x]]];
    }
    return;
  }
  for(int i = 0; ark_wide::played && i < ark_wide::crowd; i++) {  //ark_wide
    auto& h = ark_wide::heroes[i];
    if(!h.on || row < h.top || row >= h.bottom) continue;
    const auto& his = ppu.objects[h.found.from];
    const uint own = self.priority[his.priority & 3], base = 128 + ((h.found.palette < 0 ? his.palette : h.found.palette) << 4);
    const int margin = ppufast.widescreen(), first = margin ? margin - ark_wide::now.crop : 0;
    for(uint c : range(16)) h.colors[c] = luma[cgram[base + c]];
    for(uint c : range(h.found.arm < 0 ? 0 : 16)) h.arm[c] = luma[cgram[128 + (h.found.arm << 4) + c]];
    for(int x : range(h.right - h.left)) {
      const int at = h.left + x, column = at - first;
      const uint mine = priority[column & 511];
      const auto seen = [&](bool enable, const bool* window, Pixel* ground, bool where) {
        const uint most = ground[column + margin].priority;
        //a sprite before him hides him even where the ground is over it: that is how the game takes him behind a wall
        return enable && !window[ppufast.winXad(column, where)] && own > most && !(mine && before[column & 511] < h.found.from);
      };
      //1: he is what is seen there; 2: he is under it, and it may let see through. The end of render() goes on with it
      h.seen[row][at] = seen(self.aboveEnable, windowAbove, above, false) | seen(self.belowEnable, windowBelow, below, true) << 1;
      h.was[row][at] = heroes[i][column & 511];
    }
  }
  int wsl = -((int)ppufast.widescreen());
  int wsr = 256 + ((int)ppufast.widescreen());
  for(uint x : range(512)) {//
    if(!priority[x]) continue;
    uint8 source = palette[x] < 192 ? Source::OBJ1 : Source::OBJ2;
    int xc = x;//
    if(xc >= 352) xc -= 512;  //ark_wide
    if(xc < wsl || xc >= wsr || (wsobj == 3 && (xc < 0 || xc >= 256))) continue;

    uint32 mctc = luma[cgram[palette[x]]] | uint32(over[x]) << 24;  //ark_wide
    
    if(ppufast.hires() && ppufast.hd()) {
      // Match non-hires backgrounds in hires mode (see background)
      if(self.aboveEnable && !windowAbove[ppufast.winXad(xc, false)]) plotHD(above, xc, source, priority[x], mctc, true, false);
      if(self.aboveEnable && !windowAbove[ppufast.winXad(xc, false)]) plotHD(above, xc, source, priority[x], mctc, true, true);
      if(self.aboveEnable && !windowAbove[ppufast.winXad(xc, false)]) plotHD(below, xc, source, priority[x], mctc, true, false);
      if(self.aboveEnable && !windowAbove[ppufast.winXad(xc, false)]) plotHD(below, xc, source, priority[x], mctc, true, true);
    } else {
      if(self.aboveEnable && !windowAbove[ppufast.winXad(xc, false)]) plotAbove(xc, source, priority[x], mctc);
      if(self.belowEnable && !windowBelow[ppufast.winXad(xc, true)])  plotBelow(xc, source, priority[x], mctc);
    }
  }
}

//ark_wide: what sprites there are in the whole picture, to make them bigger all together
auto gather() -> void {
  auto& f = ark_wide::figures;
  f.on = false;
  if(!ark_wide::smooth || PPU::Line::count < 200 || ppu.interlace() || ppu.hires()) return;
  gathering = true;
  for(uint y = 0; y < f.kH; y++) memset(f.color[y], 0, f.kW);
  for(uint n = 0; n < PPU::Line::count; n++) {
    auto& line = ppu.lines[PPU::Line::start + n];
    if(!line.io.displayDisable && line.y < f.kH) line.renderObject(line.io.obj);
  }
  gathering = false;
  f.refine(PPU::Line::start, min(PPU::Line::start + PPU::Line::count, f.kH));
  f.on = true;
}

auto PPU::oamAddressReset() -> void {
  io.oamAddress = io.oamBaseAddress;
  oamSetFirstObject();
}

auto PPU::oamSetFirstObject() -> void {
  io.obj.first = !io.oamPriority ? 0 : io.oamAddress >> 2 & 0x7f;
}

auto PPU::readObject(uint10 address) -> uint8 {
  if(!(address & 0x200)) {
    uint n = address >> 2;  //object#
    address &= 3;
    if(address == 0) return objects[n].x;
    if(address == 1) return objects[n].y - 1;
    if(address == 2) return objects[n].character;
    return (
      objects[n].nameselect << 0
    | objects[n].palette    << 1
    | objects[n].priority   << 4
    | objects[n].hflip      << 6
    | objects[n].vflip      << 7
    );
  } else {
    uint n = (address & 0x1f) << 2;  //object#
    return (
      objects[n + 0].x >> 8 << 0
    | objects[n + 0].size   << 1
    | objects[n + 1].x >> 8 << 2
    | objects[n + 1].size   << 3
    | objects[n + 2].x >> 8 << 4
    | objects[n + 2].size   << 5
    | objects[n + 3].x >> 8 << 6
    | objects[n + 3].size   << 7
    );
  }
}

auto PPU::writeObject(uint10 address, uint8 data) -> void {
  if(!(address & 0x200)) {
    uint n = address >> 2;  //object#
    address &= 3;
    if(address == 0) { objects[n].x = objects[n].x & 0x100 | data; return; }
    if(address == 1) { objects[n].y = data + 1; return; }  //+1 => rendering happens one scanline late
    if(address == 2) { objects[n].character = data; return; }
    objects[n].nameselect = data >> 0 & 1;
    objects[n].palette    = data >> 1 & 7;
    objects[n].priority   = data >> 4 & 3;
    objects[n].hflip      = data >> 6 & 1;
    objects[n].vflip      = data >> 7 & 1;
  } else {
    uint n = (address & 0x1f) << 2;  //object#
    objects[n + 0].x = objects[n + 0].x & 0xff | data << 8 & 0x100;
    objects[n + 1].x = objects[n + 1].x & 0xff | data << 6 & 0x100;
    objects[n + 2].x = objects[n + 2].x & 0xff | data << 4 & 0x100;
    objects[n + 3].x = objects[n + 3].x & 0xff | data << 2 & 0x100;
    objects[n + 0].size = data >> 1 & 1;
    objects[n + 1].size = data >> 3 & 1;
    objects[n + 2].size = data >> 5 & 1;
    objects[n + 3].size = data >> 7 & 1;
  }
}
