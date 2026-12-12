{ pkgs ? import <nixpkgs> {} }:

pkgs.mkShell {
  nativeBuildInputs = with pkgs; [
    cmake
    antlr4
    jdk
  ];

  buildInputs = with pkgs; [
    antlr4.runtime.cpp
  ];
}
