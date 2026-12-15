DATA16 _x16@@RANDOM_ID_1@@
DATA16 _y16@@RANDOM_ID_2@@
DATA16 _width16@@RANDOM_ID_3@@
DATA16 _height16@@RANDOM_ID_4@@
MOVE32_16(@@XCoordinateRect@@, _x16@@RANDOM_ID_1@@)
MOVE32_16(@@YCoordinateRect@@, _y16@@RANDOM_ID_2@@)
MOVE32_16(@@WidthRect@@, _width16@@RANDOM_ID_3@@)
MOVE32_16(@@HeightRect@@, _height16@@RANDOM_ID_4@@)
UI_DRAW(FILLRECT, FG_COLOR, _x16@@RANDOM_ID_1@@, _y16@@RANDOM_ID_2@@, _width16@@RANDOM_ID_3@@, _height16@@RANDOM_ID_4@@)
@@REDRAW@@
