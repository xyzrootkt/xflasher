{
  description = "XFlasher - ESP32-S3 development environment";

  inputs = {
    nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
    espidf.url = "github:hnaderi/espidf-nix";
  };

  outputs = {
    nixpkgs,
    espidf,
    ...
  }: let
    system = "x86_64-linux";
    pkgs = import nixpkgs {
      inherit system;
      overlays = [espidf.overlays.default];
    };
  in {
    devShells.${system}.default = pkgs.mkShell {
      name = "xflasher";

      nativeBuildInputs = with pkgs; [
        esp-idf
        pkg-config

        rustc
        cargo
        rust-analyzer
        clang-tools

        git
        usbutils
        picocom
      ];

      buildInputs = [pkgs.udev];

      shellHook = ''
        export IDF_TARGET=esp32s3
        echo "XFlasher dev shell (ESP32-S3)"
      '';
    };
  };
}
