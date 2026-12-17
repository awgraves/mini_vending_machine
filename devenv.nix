{
  pkgs,
  lib,
  config,
  inputs,
  ...
}:
let
  zephyr = inputs.zephyr-nix.packages.${pkgs.system};
  zephyr-sdk = zephyr.sdk.override {
    targets = [
      "arm-zephyr-eabi"
      "xtensa-espressif_esp32s3_zephyr-elf"
    ];

  };
  lvglImgPython = pkgs.python3.withPackages (ps: [
    ps.pypng
    ps.lz4
    ps.pillow
  ]);
in
{
  # https://devenv.sh/basics/

  env.GREET = "Mini Vending Machine DevEnv";
  env.ZEPHYR_TOOLCHAIN_VARIANT = "zephyr";
  env.ZEPHYR_SDK_INSTALL_DIR = "${zephyr-sdk}";

  packages = [
    pkgs.cmake
    pkgs.ninja
    pkgs.dtc
    pkgs.dfu-util
    pkgs.picocom
    pkgs.esptool
    pkgs.pngquant

    zephyr.pythonEnv
    zephyr.hosttools-nix
    zephyr-sdk
  ];

  languages = {
    c = {
      enable = true;
      lsp = {
        enable = true;
        package = pkgs.clang-tools;
      };
    };
  };

  # https://devenv.sh/basics/
  enterShell = ''
    if [ ! -d .venv ]; then
      echo "No .venv found, running first-time setup (this may take a while)..."
      make setup
    fi
  '';

  env.LVGL_IMAGE_PY = "./scripts/LVGLImage.py";
  scripts.lvgl-img.exec = ''
    ${lvglImgPython}/bin/python3 "$LVGL_IMAGE_PY" "$@"
  '';

}
