package {
import flash.display.*;
import flash.geom.*;
[SWF(width="950", height="560", frameRate="25")]
public class WideProbe extends Sprite {
public function WideProbe(){
 var group:Sprite=new Sprite();
 stage.color=0x343448;
 for(var row:int=0;row<4;row++){
  var layer:Sprite=new Sprite();group.addChild(layer);layer.x=12;layer.y=14+row*138;
  var g:Graphics=layer.graphics;
  var m:Matrix=new Matrix();
  m.createGradientBox(260,145,0.2,295,-5);
  var spread:String=row==0||row==3?"reflect":"repeat";
  var kind:String=row==0||row==2?"linear":"radial";
  var colors:Array=[0xF32C59,0x24EFBC,0xffd600];
  var ratios:Array=[34,93,195];
  var alphas:Array=[1,0.75,1];
  if(row<2){
    g.beginGradientFill(kind,colors,alphas,ratios,m,spread,"rgb",0.3);
    g.drawRoundRect(0,0,894,108,38,38);g.endFill();
  } else {
    g.lineStyle(39,0);
    g.lineGradientStyle(kind,colors,alphas,ratios,m,spread,"linearRGB",-0.6);
    g.drawRoundRect(24,18,845,80,40,40);
  }
 }
 var pixels:BitmapData=new BitmapData(950,560,true,0);
 pixels.draw(group,new Matrix(0.99,-0.01,0.03,1,1,5));
 addChild(new Bitmap(pixels));
}
}
}