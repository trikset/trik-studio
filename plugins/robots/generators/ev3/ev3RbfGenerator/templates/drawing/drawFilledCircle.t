DATA16 _x16@@RANDOM_ID_1@@
DATA16 _y16@@RANDOM_ID_2@@
DATA16 _radius16@@RANDOM_ID_3@@
MOVE32_16(@@XCoordinateCircle@@, _x16@@RANDOM_ID_1@@)
MOVE32_16(@@YCoordinateCircle@@, _y16@@RANDOM_ID_2@@)
MOVE32_16(@@CircleRadius@@, _radius16@@RANDOM_ID_3@@)
UI_DRAW(FILLCIRCLE, FG_COLOR, _x16@@RANDOM_ID_1@@, _y16@@RANDOM_ID_2@@, _radius16@@RANDOM_ID_3@@)
@@REDRAW@@
