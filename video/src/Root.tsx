import React from "react";
import { Composition } from "remotion";
import { Apresentacao, FPS } from "./Apresentacao";
import roteiro from "./roteiro.json";

export const Root: React.FC = () => (
  <Composition
    id="Apresentacao"
    component={Apresentacao}
    durationInFrames={Math.ceil(roteiro.duracaoTotal * FPS)}
    fps={FPS}
    width={1920}
    height={1080}
  />
);
