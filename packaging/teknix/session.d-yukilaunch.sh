# /etc/teknix/session.d/yukilaunch.sh: YukiLaunch as the handheld front end (in place of ES-DE).
# teknix-handheld-session runs ${TEKNIX_FRONTEND:-es-de}; ES-DE stays installed and its data is what YukiLaunch reads.
export TEKNIX_FRONTEND=yukilaunch
# Wayland under sway/gamescope; Qt Quick's GL ES renderer (Panfrost, Valkyrie GL)
export QT_QPA_PLATFORM=wayland
export QSG_RHI_BACKEND=opengl
