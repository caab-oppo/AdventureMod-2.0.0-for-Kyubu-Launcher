// Neutral: zeigt das Bild unveraendert (Vorlage fuer eigene Shader).
sampler2D bild : register(s0);
float4 p : register(c0);
float4 main(float2 uv : TEXCOORD0) : COLOR0 { return float4(tex2D(bild, uv).rgb, 1.0); }
