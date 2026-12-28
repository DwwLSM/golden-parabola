// =============================================================================
// src/app/mega_venues/mega_venue_graphics.cpp — In-RAM 1024x1024 Procedural
//   3D Signage Atlases using stb_truetype on gp_ui_subset.ttf (v0.1.15.1)
// =============================================================================

#define GP_NO_STB_TRUETYPE_IMPL 1
#include "app/mega_venues/mega_venue_graphics.hpp"
#include "app/comic_con/comic_con_graphics.hpp"

namespace gp::app::mega_venues {

ProceduralRgbaTexture generate_mega_venue_signage_atlas(
    ExteriorVenueKind kind,
    uint8_t accent_palette,
    const std::string& font_path)
{
    gp::app::comic_con::detail_gfx::Canvas1024 cv{};
    (void)cv.load_font(font_path);

    if (kind == ExteriorVenueKind::School90s) {
        // Panel 0 [0..512, 0..256]: Red/Gold Campus Teaching Building Banner
        cv.fill_grad_v(0, 0, 512, 256, 168, 28, 28, 132, 18, 22);
        cv.stroke_rect(8, 8, 504, 248, 5, 248, 212, 68, 0.96f);
        cv.draw_text_centered(256.0f, 38.0f, 54.0f, "黄金实验中学", 255, 236, 98, 1.0f, true);
        cv.draw_text_centered(256.0f, 122.0f, 34.0f, "勤奋 · 团结 · 文明如厕", 255, 250, 235, 0.98f, true);
        cv.draw_text_centered(256.0f, 184.0f, 22.0f, "90S RETRO MEGA CAMPUS", 252, 216, 120, 0.92f, false);

        // Panel 1 [512..1024, 0..256]: Skybridge / Corridor Banner
        cv.fill_grad_v(512, 0, 1024, 256, 26, 74, 52, 18, 54, 38);
        cv.stroke_rect(520, 8, 1016, 248, 5, 244, 234, 198, 0.92f);
        cv.draw_text_centered(768.0f, 44.0f, 46.0f, "好好学习 · 天天向上", 255, 244, 152, 1.0f, true);
        cv.draw_text_centered(768.0f, 124.0f, 32.0f, "走廊禁止奔跑 · 向前一小步", 240, 250, 242, 0.96f, true);
        cv.draw_text_centered(768.0f, 184.0f, 22.0f, "1F 操场  |  2F 空中连廊  |  3F 观景廊", 172, 238, 194, 0.95f, false);

        // Panel 2 [0..512, 256..512]: Outdoor Tuck Shop Sign
        cv.fill_grad_v(0, 256, 512, 512, 236, 162, 34, 204, 112, 24);
        cv.fill_rect(0, 256, 512, 296, 188, 34, 28, 1.0f);
        cv.stroke_rect(8, 264, 504, 504, 4, 255, 244, 204, 0.96f);
        cv.draw_text_centered(256.0f, 262.0f, 26.0f, "CAMPUS TUCK SHOP · 课间补给站", 255, 245, 210, 1.0f, true);
        cv.draw_text_centered(256.0f, 324.0f, 56.0f, "校园小卖部", 255, 255, 245, 1.0f, true);
        cv.draw_text_centered(256.0f, 408.0f, 28.0f, "橘子汽水 · 冰袋酸梅汤 · 冰棍零食", 64, 24, 14, 0.96f, true);

        // Panel 3 [512..1024, 256..512]: Classic Green Chalkboard
        cv.fill_grad_v(512, 256, 1024, 512, 28, 68, 44, 22, 56, 36);
        cv.stroke_rect(518, 262, 1018, 506, 8, 138, 92, 52, 1.0f);
        cv.draw_text_centered(768.0f, 290.0f, 38.0f, "高三（2）班 · 黄金抛物线", 246, 248, 240, 0.95f, true);
        cv.draw_text_centered(768.0f, 356.0f, 32.0f, "y = -a(x - h)^2 + k", 255, 240, 152, 0.95f, false);
        cv.draw_text_centered(768.0f, 418.0f, 28.0f, "距离高考 100 天 · 全力以赴！", 184, 242, 206, 0.92f, false);

        // Panel 4 [0..512, 512..768]: Floor & Facility Directory
        cv.fill_grad_v(0, 512, 512, 768, 242, 238, 222, 226, 222, 204);
        cv.fill_rect(0, 512, 512, 566, 38, 96, 68, 1.0f);
        cv.stroke_rect(6, 518, 506, 762, 4, 38, 96, 68, 1.0f);
        cv.draw_text_centered(256.0f, 524.0f, 30.0f, "教学楼导览 · FLOOR GUIDE", 255, 252, 240, 1.0f, true);
        cv.draw_text(28.0f, 588.0f, 26.0f, "3F  观景环廊 · 教师办公室", 34, 48, 40, 0.96f, true);
        cv.draw_text(28.0f, 640.0f, 26.0f, "2F  微机室 · 图书馆 · 实验室", 34, 48, 40, 0.96f, true);
        cv.draw_text(28.0f, 692.0f, 26.0f, "1F  教室 · 篮球场 · 操场小卖部", 34, 48, 40, 0.96f, true);

        // Panel 5 [512..1024, 512..768]: Honor Roll / Campus Bulletin
        cv.fill_grad_v(512, 512, 1024, 768, 246, 240, 228, 232, 224, 210);
        cv.fill_rect(512, 512, 1024, 564, 186, 42, 36, 1.0f);
        cv.stroke_rect(518, 518, 1018, 762, 4, 186, 42, 36, 1.0f);
        cv.draw_text_centered(768.0f, 522.0f, 32.0f, "校园光荣榜 · 卫生评比公告", 255, 244, 186, 1.0f, true);
        cv.draw_text_centered(768.0f, 594.0f, 30.0f, "模范男厕静音奖：高三（2）班", 42, 38, 36, 0.95f, true);
        cv.draw_text_centered(768.0f, 660.0f, 26.0f, "注意：课间上厕所需保持抛物线稳定", 92, 46, 36, 0.94f, false);
    } else if (kind == ExteriorVenueKind::Nightclub) {
        const uint8_t p1r = (accent_palette == 1u) ? 186 : ((accent_palette == 2u) ? 168 : 38);
        const uint8_t p1g = (accent_palette == 1u) ? 74  : ((accent_palette == 2u) ? 250 : 238);
        const uint8_t p1b = (accent_palette == 1u) ? 255 : ((accent_palette == 2u) ? 62  : 255);
        const uint8_t p2r = (accent_palette == 1u) ? 255 : ((accent_palette == 2u) ? 255 : 255);
        const uint8_t p2g = (accent_palette == 1u) ? 206 : ((accent_palette == 2u) ? 54  : 62);
        const uint8_t p2b = (accent_palette == 1u) ? 68  : ((accent_palette == 2u) ? 92  : 178);

        // Panel 0 [0..1024, 0..340]: Giant Main DJ Equalizer LED Backdrop
        cv.fill_grad_v(0, 0, 1024, 340, 12, 8, 28, 32, 12, 58);
        for (int i = 0; i < 32; ++i) {
            const int bx = 18 + i * 31;
            const int bh = 46 + ((i * 67 + 23) % 130);
            const bool alt = (i % 2 == 0);
            cv.fill_rect(bx, 332 - bh, bx + 22, 332, alt ? p1r : p2r, alt ? p1g : p2g, alt ? p1b : p2b, 0.50f);
            cv.fill_rect(bx, 332 - bh, bx + 22, 340 - bh, 255, 255, 255, 0.88f);
        }
        cv.stroke_rect(8, 8, 1016, 332, 5, p1r, p1g, p1b, 0.94f);
        cv.stroke_rect(18, 18, 1006, 322, 2, p2r, p2g, p2b, 0.90f);
        cv.draw_text_centered(512.0f, 44.0f, 76.0f, "CYBER PARABOLA", 255, 250, 255, 1.0f, true);
        cv.draw_text_centered(512.0f, 134.0f, 52.0f, "赛博夜店综合体 · LIVE DJ", p1r, p1g, p1b, 1.0f, true);
        cv.draw_text_centered(512.0f, 214.0f, 30.0f, "MEGA DANCEFLOOR  ·  VIP MEZZANINE  ·  NEON BAR", p2r, p2g, p2b, 0.96f, true);

        // Panel 1 [0..512, 340..540]: Neon Welcome Arch
        cv.fill_grad_v(0, 340, 512, 540, 16, 12, 36, 38, 14, 62);
        cv.stroke_rect(8, 348, 504, 532, 5, p2r, p2g, p2b, 0.95f);
        cv.draw_text_centered(256.0f, 376.0f, 48.0f, "赛博霓虹主厅", p1r, p1g, p1b, 1.0f, true);
        cv.draw_text_centered(256.0f, 446.0f, 30.0f, "VIP LOUNGE & DANCE ARENA", 252, 240, 255, 0.96f, true);

        // Panel 2 [512..1024, 340..540]: Cocktail Bar & Arcade
        cv.fill_grad_v(512, 340, 1024, 540, 14, 24, 44, 24, 14, 52);
        cv.stroke_rect(520, 348, 1016, 532, 5, p1r, p1g, p1b, 0.95f);
        cv.draw_text_centered(768.0f, 376.0f, 46.0f, "霓虹长吧 · 复古街机", p2r, p2g, p2b, 1.0f, true);
        cv.draw_text_centered(768.0f, 446.0f, 28.0f, "COCKTAIL BAR  &  RETRO ARCADE", 190, 245, 255, 0.95f, true);

        // Panel 3 [0..512, 540..760]: 2F VIP Mezzanine Sky-Bar
        cv.fill_grad_v(0, 540, 512, 760, 28, 14, 48, 16, 10, 34);
        cv.stroke_rect(8, 548, 504, 752, 5, 255, 212, 78, 0.95f);
        cv.draw_text_centered(256.0f, 580.0f, 46.0f, "2F VIP 夹层高空吧", 255, 224, 104, 1.0f, true);
        cv.draw_text_centered(256.0f, 654.0f, 28.0f, "CHAMPAGNE SKY-BAR · OVERLOOK", p1r, p1g, p1b, 0.95f, true);

        // Panel 4 [512..1024, 540..760]: Neon Back-Alley Sign
        cv.fill_grad_v(512, 540, 1024, 760, 18, 10, 32, 46, 12, 48);
        cv.stroke_rect(520, 548, 1016, 752, 5, p2r, p2g, p2b, 0.96f);
        cv.draw_text_centered(768.0f, 580.0f, 48.0f, "霓虹后巷 · 通宵营业", 255, 250, 255, 1.0f, true);
        cv.draw_text_centered(768.0f, 656.0f, 28.0f, "NEON ALLEY · VIP BOOTHS · 24H", p1r, p1g, p1b, 0.96f, true);
    } else {
        // Institutional Office Signage Atlas
        // Panel 0 [0..1024, 0..320]: Grand Corporate Marble Logo Wall
        cv.fill_grad_v(0, 0, 1024, 320, 28, 42, 54, 18, 28, 38);
        cv.fill_rect(0, 0, 1024, 14, 218, 182, 92, 1.0f);
        cv.fill_rect(0, 306, 1024, 320, 218, 182, 92, 1.0f);
        cv.stroke_rect(18, 24, 1006, 296, 3, 218, 182, 92, 0.85f);
        cv.draw_text_centered(512.0f, 50.0f, 64.0f, "黄金抛物线集团总部", 248, 224, 134, 1.0f, true);
        cv.draw_text_centered(512.0f, 142.0f, 38.0f, "GOLDEN PARABOLA CORPORATE TOWER", 224, 236, 244, 0.95f, true);
        cv.draw_text_centered(512.0f, 214.0f, 26.0f, "1F 大堂广场   |   2F 综合办公   |   3F 总监与机房   |   RF 屋顶全景露台", 156, 212, 226, 0.95f, false);

        // Panel 1 [0..512, 320..540]: Elevator & Floor Directory
        cv.fill_grad_v(0, 320, 512, 540, 234, 238, 240, 214, 220, 224);
        cv.fill_rect(0, 320, 512, 370, 34, 58, 72, 1.0f);
        cv.stroke_rect(6, 326, 506, 534, 4, 34, 58, 72, 1.0f);
        cv.draw_text_centered(256.0f, 330.0f, 28.0f, "楼层导览 · DIRECTORY", 248, 232, 158, 1.0f, true);
        cv.draw_text(26.0f, 384.0f, 24.0f, "RF  屋顶全景城市观景台 · SKY DECK", 28, 42, 52, 0.96f, true);
        cv.draw_text(26.0f, 420.0f, 24.0f, "3F  总监全景角办 · 闪烁机房 · 档案室", 28, 42, 52, 0.96f, true);
        cv.draw_text(26.0f, 456.0f, 24.0f, "2F  开放工位 · 玻璃会议室 · 茶水间", 28, 42, 52, 0.96f, true);
        cv.draw_text(26.0f, 492.0f, 24.0f, "1F  大堂前台 · 咖啡亭 · 城市入口广场", 28, 42, 52, 0.96f, true);

        // Panel 2 [512..1024, 320..540]: Bureaucratic Atrium Slogan Banner
        cv.fill_grad_v(512, 320, 1024, 540, 152, 28, 30, 114, 20, 24);
        cv.stroke_rect(520, 328, 1016, 532, 5, 248, 216, 86, 0.95f);
        cv.draw_text_centered(768.0f, 356.0f, 44.0f, "科学排泄示范大楼", 255, 236, 116, 1.0f, true);
        cv.draw_text_centered(768.0f, 428.0f, 30.0f, "效率与体面并重 · 争创静音标杆", 255, 248, 236, 0.96f, true);
        cv.draw_text_centered(768.0f, 482.0f, 22.0f, "MODEL HYDRATION & ERGONOMICS BUREAU", 242, 204, 134, 0.92f, false);

        // Panel 3 [0..512, 540..760]: Rooftop Observation Deck Sign
        cv.fill_grad_v(0, 540, 512, 760, 22, 46, 72, 16, 28, 48);
        cv.stroke_rect(8, 548, 504, 752, 5, 118, 214, 255, 0.95f);
        cv.draw_text_centered(256.0f, 578.0f, 44.0f, "屋顶全景观景台", 255, 242, 164, 1.0f, true);
        cv.draw_text_centered(256.0f, 648.0f, 30.0f, "PANORAMIC SKYLINE DECK · RF", 136, 224, 255, 0.96f, true);
        cv.draw_text_centered(256.0f, 700.0f, 22.0f, "360° 城市天际线 · 摸鱼吹风专区", 232, 242, 250, 0.92f, false);

        // Panel 4 [512..1024, 540..760]: Department Plaques
        cv.fill_grad_v(512, 540, 1024, 760, 40, 56, 68, 28, 40, 50);
        cv.stroke_rect(520, 548, 1016, 752, 4, 210, 184, 108, 0.92f);
        cv.draw_text_centered(768.0f, 580.0f, 40.0f, "综合办公区 · 会议室", 252, 248, 236, 1.0f, true);
        cv.draw_text_centered(768.0f, 650.0f, 32.0f, "总监办公室  |  服务器机房", 158, 226, 255, 0.96f, true);
    }

    auto raw = cv.export_gl_atlas();
    ProceduralRgbaTexture out{};
    out.width = raw.width;
    out.height = raw.height;
    out.pixels = std::move(raw.pixels);
    return out;
}

} // namespace gp::app::mega_venues
