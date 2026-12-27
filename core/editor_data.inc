// 音符編集用のデータ
struct ENote { int tick, len, t0, l0; unsigned char n, v, ch, n0; bool sel, was; };
struct EAtt { Ev e; int note, rel; };           // 音符以外のイベント。note >= 0 ならその音符に付いて動く
inline const char* const kSnapN[] = {"1小節", "1/2", "1/4", "1/8", "1/16", "1/32", "1/8 三連", "1/16 三連", "そろえない"};
inline const int kSnapT[] = {3840, 1920, 960, 480, 240, 120, 320, 160, 1};
enum { E_NONE, E_MOVE, E_SIZE, E_BOX, E_ERASE, E_PINCH };
